#!/usr/bin/env python3
"""RetroZilla screenshot-comparison reftest runner (kanban cards 110, 180).

Card 180: WPT suites resolve their roots from $RZ_WPT_DIR (populated by
tools/import_wpt_reftests.py) first and fall back to ../pbrowser, so the
gate's reftest stage works on a fresh public clone.

Discovers WPT/Ladybird-style reftest pairs (`<link rel="match|mismatch">`),
renders test AND reference pages through ONE browser process per batch (a
driver page loads each page into a full-window iframe), screenshots the X root
window with ImageMagick `import`, and compares pixels with a per-channel
tolerance (honouring `<meta name="fuzzy">`).

Results per test: PASS / FAIL (pixel mismatch) / BLANK (both sides render
blank -- flagged, never counted as pass) / ERROR / TIMEOUT / CRASH (browser
died; the run resumes with a fresh process).

Usage:
  python3 scripts/run_reftests.py [--root DIR]... [--max N] [--fast]
  python3 scripts/run_reftests.py --self-test   # a deliberately broken pair must FAIL

Exit code: 0 when no ERROR/TIMEOUT/CRASH happened (pixel FAILs are reported
but do not fail the run; ratcheting expectations land with card 111).
--self-test exits 0 only if the broken pair is detected as FAIL.
Python 3 standard library only. Scratch files live in a system temp dir.
"""

import argparse
import http.server
import json
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xvfb_util import start_xvfb, stop_xvfb

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(REPO, "obj-linux-release", "dist", "bin")
RETROZILLA = os.path.join(BIN, "retrozilla")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
PBROWSER = os.path.normpath(os.path.join(REPO, "..", "pbrowser"))
DRIVER = os.path.join(REPO, "tools", "reftest", "driver.htm")

# Top-level dirs of an upstream WPT checkout that reftests reference through
# root-absolute URLs (/css/... /common/... /resources/... /fonts/...).
WPT_SERVE_TOPDIRS = {"css", "common", "resources", "fonts", "images"}


def wpt_dir():
    """Public WPT checkout dir (kanban card 180): $RZ_WPT_DIR or the default
    cache location populated by tools/import_wpt_reftests.py."""
    env = os.environ.get("RZ_WPT_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla", "wpt")


def expand_suite_path(p):
    """Expand the ${RZ_WPT_DIR} placeholder in tests/suites.json root paths."""
    return os.path.normpath(os.path.join(REPO, p.replace("${RZ_WPT_DIR}", wpt_dir())))

VIEW_W, VIEW_H = 800, 600
CHANNEL_TOLERANCE = 2
PAGE_TIMEOUT = 25
SKIP_DIRS = {"reference", "support", "resources", "expected", ".git"}

LINK_RE = re.compile(r'<link[^>]+rel="(match|mismatch)"[^>]+href="([^"]+)"', re.I)
LINK_RE2 = re.compile(r'<link[^>]+href="([^"]+)"[^>]+rel="(match|mismatch)"', re.I)
FUZZY_RE = re.compile(r'<meta[^>]+name="fuzzy"[^>]+content="([^"]+)"', re.I)


# ------------------------------------------------------------ PNG decoding

def decode_png(path):
    """Minimal PNG decoder: 8-bit RGB/RGBA, non-interlaced -> (w, h, RGBA bytes)."""
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not a png")
    pos = 8
    width = height = bitdepth = colortype = None
    idat = b""
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            width, height, bitdepth, colortype = struct.unpack(">IIBB", chunk[:10])
        elif ctype == b"IDAT":
            idat += chunk
        elif ctype == b"IEND":
            break
    if bitdepth != 8 or colortype not in (2, 6):
        raise ValueError("unsupported png (depth=%d type=%d)" % (bitdepth, colortype))
    nch = 3 if colortype == 2 else 4
    raw = zlib.decompress(idat)
    stride = width * nch
    out = bytearray(width * height * 4)
    prev = bytearray(stride)
    p = 0
    for y in range(height):
        f = raw[p]; p += 1
        line = bytearray(raw[p:p + stride]); p += stride
        if f == 1:
            for i in range(nch, stride):
                line[i] = (line[i] + line[i - nch]) & 0xFF
        elif f == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif f == 3:
            for i in range(stride):
                a = line[i - nch] if i >= nch else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif f == 4:
            for i in range(stride):
                a = line[i - nch] if i >= nch else 0
                b = prev[i]
                c = prev[i - nch] if i >= nch else 0
                pp = a + b - c
                pa, pb, pc = abs(pp - a), abs(pp - b), abs(pp - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
        for x in range(width):
            o = (y * width + x) * 4
            out[o] = line[x * nch]
            out[o + 1] = line[x * nch + 1]
            out[o + 2] = line[x * nch + 2]
            out[o + 3] = line[x * nch + 3] if nch == 4 else 255
        prev = line
    return width, height, bytes(out)


def compare_images(a, b, fuzzy=None):
    """(match, max_diff, diff_pixels). fuzzy = ((md_lo, md_hi), (tp_lo, tp_hi))."""
    w1, h1, d1 = a
    w2, h2, d2 = b
    if (w1, h1) != (w2, h2):
        return False, 255, w1 * h1
    max_diff = 0
    diff = 0
    for i in range(0, len(d1), 4):
        for c in range(3):
            dd = abs(d1[i + c] - d2[i + c])
            if dd > max_diff:
                max_diff = dd
        if abs(d1[i] - d2[i]) > CHANNEL_TOLERANCE or \
           abs(d1[i + 1] - d2[i + 1]) > CHANNEL_TOLERANCE or \
           abs(d1[i + 2] - d2[i + 2]) > CHANNEL_TOLERANCE:
            diff += 1
    if fuzzy:
        (md_lo, md_hi), (tp_lo, tp_hi) = fuzzy
        return (md_lo <= max_diff <= md_hi) and (tp_lo <= diff <= tp_hi), max_diff, diff
    return max_diff <= CHANNEL_TOLERANCE and diff == 0, max_diff, diff


def is_blank(img):
    _, _, d = img
    first = d[0:3]
    step = max(1, (len(d) // 4) // 4000)
    for i in range(0, len(d) // 4, step):
        o = i * 4
        if abs(d[o] - first[0]) > CHANNEL_TOLERANCE or \
           abs(d[o + 1] - first[1]) > CHANNEL_TOLERANCE or \
           abs(d[o + 2] - first[2]) > CHANNEL_TOLERANCE:
            return False
    return True


# -------------------------------------------------------------- discovery

def discover(roots):
    tests = []
    for root in roots:
        for dirpath, dirnames, filenames in os.walk(root):
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
            for fn in sorted(filenames):
                if not fn.endswith((".html", ".htm", ".xht", ".xhtml")):
                    continue
                path = os.path.join(dirpath, fn)
                try:
                    with open(path, encoding="utf-8", errors="replace") as fh:
                        text = fh.read(65536)
                except OSError:
                    continue
                refs = [(m.group(1).lower(), m.group(2)) for m in LINK_RE.finditer(text)]
                refs += [(m.group(2).lower(), m.group(1)) for m in LINK_RE2.finditer(text)]
                if not refs:
                    continue
                fuzzy = None
                fm = FUZZY_RE.search(text)
                if fm:
                    md = re.search(r"maxDifference=(\d+)(?:-(\d+))?", fm.group(1))
                    tp = re.search(r"totalPixels=(\d+)(?:-(\d+))?", fm.group(1))
                    if md:
                        md_r = (int(md.group(1)), int(md.group(2)) if md.group(2) else int(md.group(1)))
                        tp_r = (int(tp.group(1)), int(tp.group(2)) if tp.group(2) else int(tp.group(1))) if tp else (0, 0)
                        fuzzy = (md_r, tp_r)
                tests.append({"path": path, "root": root, "refs": refs, "fuzzy": fuzzy})
    return tests


# ------------------------------------------------- suites and expectations

SUITES_JSON = os.path.join(REPO, "tests", "suites.json")
MANIFEST = os.path.normpath(os.path.join(REPO, "..", "pbrowser", "tests", "external", "MANIFEST.md"))
WPT_PIN_MARKER = ".rz-wpt-pin"


def verify_wpt_pin(want):
    """Card 180: verify the public WPT checkout against the pinned commit.
    Prefers `git rev-parse HEAD` when $RZ_WPT_DIR is a git checkout, then the
    .rz-wpt-pin marker written by tools/import_wpt_reftests.py, and only then
    the private ../pbrowser MANIFEST.md (never required when a public WPT
    checkout is present). Returns True when the pin is verified."""
    wpt = wpt_dir()
    if os.path.isdir(os.path.join(wpt, ".git")):
        try:
            head = subprocess.check_output(
                ["git", "-C", wpt, "rev-parse", "HEAD"], text=True).strip()
        except (OSError, subprocess.CalledProcessError):
            head = None
        return head == want
    marker = os.path.join(wpt, WPT_PIN_MARKER)
    if os.path.isfile(marker):
        with open(marker) as fh:
            return fh.read().strip() == want
    return verify_manifest_pin(want)


def verify_manifest_pin(want):
    """Legacy pin check via ../pbrowser/tests/external/MANIFEST.md."""
    try:
        with open(MANIFEST) as fh:
            manifest = fh.read()
    except OSError:
        return False
    return want in manifest


def load_suite(name):
    """Resolve a suite from tests/suites.json. Returns (roots, limit, pin,
    canonical_root) or raises SystemExit with NOT RUN when the corpus is
    missing/unpinned. Roots listed with the ${RZ_WPT_DIR} placeholder are
    tried in order and the first existing one wins; plain relative roots keep
    the legacy all-must-exist behaviour."""
    with open(SUITES_JSON) as fh:
        cfg = json.load(fh)
    if name not in cfg["suites"]:
        print("NOT RUN  suite %r not defined in tests/suites.json" % name)
        raise SystemExit(2)
    spec = cfg["suites"][name]
    raw_roots = spec["roots"]
    roots = [expand_suite_path(r) for r in raw_roots]
    if any("${RZ_WPT_DIR}" in r for r in raw_roots):
        existing = [r for r in roots if os.path.isdir(r)]
        if not existing:
            print("NOT RUN  suite %r corpus missing: %s" % (name, roots[0]))
            raise SystemExit(2)
        roots = [existing[0]]
    else:
        for r in roots:
            if not os.path.isdir(r):
                print("NOT RUN  suite %r corpus missing: %s" % (name, r))
                raise SystemExit(2)
    canonical = expand_suite_path(spec["canonical_root"]) if spec.get("canonical_root") else roots[0]
    pin = spec.get("pin")
    if pin:
        want = cfg["pins"][pin]
        if pin == "wpt":
            ok = verify_wpt_pin(want)
            if not ok:
                print("NOT RUN  suite %r pinned WPT commit %s not verified "
                      "(checked $RZ_WPT_DIR=%s git HEAD / %s, then %s)"
                      % (name, want, wpt_dir(), WPT_PIN_MARKER, MANIFEST))
                raise SystemExit(2)
        else:
            if not verify_manifest_pin(want):
                print("NOT RUN  suite %r pin cannot be checked: %s missing or "
                      "pinned commit %s not found in MANIFEST.md" % (name, MANIFEST, want))
                raise SystemExit(2)
    return roots, spec.get("limit", 0), pin, canonical


def expectations_path(suite):
    return os.path.join(REPO, "tests", "expectations", suite + ".txt")


def load_expectations(path):
    exp = {}
    if os.path.isfile(path):
        with open(path) as fh:
            for line in fh:
                line = line.rstrip("\n")
                if not line or line.startswith("#"):
                    continue
                status, _, test = line.partition("\t")
                exp[test] = status
    return exp


def ratchet(rows, suite, update=False, keymap=None):
    """Compare results against tests/expectations/<suite>.txt.
    Lost passes and unrecorded new passes both fail the run.
    keymap (test path -> expectation key) keeps keys stable when the suite
    root comes from $RZ_WPT_DIR instead of ../pbrowser (card 180).
    Returns list of violation strings."""
    path = expectations_path(suite)
    exp = load_expectations(path)
    violations = []
    new_exp = {}
    for tpath, status, detail, secs in rows:
        key = (keymap or {}).get(tpath) or os.path.relpath(tpath, REPO)
        new_exp[key] = status
        if update:
            continue
        old = exp.get(key)
        if old == "PASS" and status != "PASS":
            violations.append("LOST PASS: %s (was PASS, now %s: %s)" % (key, status, detail))
        elif old is None and status == "PASS":
            violations.append("NEW PASS not recorded: %s (record it in %s)" % (key, path))
    if update:
        with open(path, "w") as fh:
            fh.write("# expectations for suite %s (generated by --update-expectations)\n" % suite)
            for key in sorted(new_exp):
                fh.write("%s\t%s\n" % (new_exp[key], key))
        print("wrote %d expectations to %s" % (len(new_exp), path))
    return violations


# ------------------------------------------------------------- http server

class State:
    lock = threading.Lock()
    tests = []
    roots = []
    wpt_dir = None      # public WPT checkout ($RZ_WPT_DIR / cache dir), card 180
    queue = []          # list of url paths to shoot
    shots = {}          # queue index -> png path
    current = None
    done = threading.Event()
    shot_cb = None


STATE = State()


class Handler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=REPO, **kwargs)

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        path = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)
        if path == "/driver.htm":
            with open(DRIVER, "rb") as fh:
                body = fh.read()
            ctype = "text/html"
        else:
            full = None
            for root in STATE.roots:
                cand = os.path.join(root, path.lstrip("/"))
                if os.path.isfile(cand):
                    full = cand
                    break
            if full is None and STATE.wpt_dir:
                # Card 180: serve root-absolute upstream WPT URLs
                # (/css/... /common/... /resources/... etc.) from the public
                # $RZ_WPT_DIR checkout.
                top = path.lstrip("/").split("/", 1)[0]
                if top in WPT_SERVE_TOPDIRS:
                    cand = os.path.join(STATE.wpt_dir, path.lstrip("/"))
                    if os.path.isfile(cand):
                        full = cand
            if full is None and "/reference/" in path:
                ref_name = os.path.basename(path)
                ref_dirs = []
                if STATE.wpt_dir:
                    ref_dirs += [
                        os.path.join(STATE.wpt_dir, "css", "reference"),
                        os.path.join(STATE.wpt_dir, "css", "CSS2", "reference"),
                    ]
                ref_dirs += [
                    os.path.join(PBROWSER, "tests", "external", "wpt-css-modern", "css", "reference"),
                    os.path.join(PBROWSER, "tests", "external", "ladybird", "expected", "wpt-import", "css", "reference"),
                    os.path.join(PBROWSER, "tests", "external", ".src", "wpt", "css", "reference"),
                    os.path.join(PBROWSER, "tests", "external", "wpt-css2", "css", "CSS2", "reference"),
                ]
                for ref_dir in ref_dirs:
                    cand = os.path.join(ref_dir, ref_name)
                    if os.path.isfile(cand):
                        full = cand
                        break
            if full is None:
                return super().do_GET()
            with open(full, "rb") as fh:
                body = fh.read()
            if full.endswith((".xhtml", ".xht")):
                ctype = "application/xhtml+xml"
            elif full.endswith((".html", ".htm")):
                ctype = "text/html"
            elif full.endswith(".css"):
                ctype = "text/css"
            elif full.endswith(".js"):
                ctype = "text/javascript"
            else:
                ctype = "application/octet-stream"
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        parts = urllib.parse.urlsplit(self.path)
        if parts.path != "/rz-rt":
            self.send_error(404)
            return
        msg = urllib.parse.parse_qs(parts.query).get("msg", [""])[0]
        with STATE.lock:
            if msg == "hello":
                base = "http://127.0.0.1:%d/" % self.server.server_address[1]
                skip = ",".join(str(i) for i in sorted(STATE.shots))
                body = ("queue %s skip %s base %s" % (" ".join(STATE.queue), skip, base)).encode()
            elif msg.startswith("ready "):
                idx = int(msg.split()[1])
                STATE.current = idx
                if STATE.shot_cb:
                    STATE.shots[idx] = STATE.shot_cb(idx)
                body = b"next"
            elif msg == "done":
                STATE.done.set()
                body = b"ok"
            else:
                body = b"ok"
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


# ---------------------------------------------------------------- browser

def launch_browser(display, home, url):
    env = dict(os.environ, HOME=home, DISPLAY=display, MOZILLA_FIVE_HOME=BIN,
               LD_LIBRARY_PATH=BIN)
    return subprocess.Popen([RUN_MOZILLA, RETROZILLA, "-no-remote", "-profile",
                             os.path.join(home, "prof"), url],
                            env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                            preexec_fn=os.setsid)


def screenshot(display, path):
    env = dict(os.environ, DISPLAY=display)
    subprocess.run(["import", "-window", "root", "png:" + path],
                   env=env, timeout=30, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def drive(queue, display, home, port, tmp, on_crash=None):
    """Drive one browser process through queue (url paths). Shots land in
    STATE.shots. Resumes after crash/timeout with a fresh process."""
    STATE.queue = queue
    STATE.done.clear()
    url = "http://127.0.0.1:%d/driver.htm" % port
    pending = list(range(len(queue)))
    while pending:
        proc = launch_browser(display, home, url)
        inflight = None
        deadline = time.time() + PAGE_TIMEOUT
        try:
            while pending:
                if proc.poll() is not None:
                    if inflight is not None:
                        STATE.shots[inflight] = None  # crashed
                        if on_crash:
                            on_crash(inflight, "CRASH")
                        pending.remove(inflight)
                    break
                with STATE.lock:
                    cur = STATE.current
                    if STATE.done.is_set():
                        pending = []
                        break
                if cur is not None and cur != inflight:
                    inflight = cur
                    deadline = time.time() + PAGE_TIMEOUT
                if inflight is not None and time.time() > deadline:
                    STATE.shots[inflight] = None
                    if on_crash:
                        on_crash(inflight, "TIMEOUT")
                    pending.remove(inflight)
                    inflight = None
                    break
                time.sleep(0.2)
        finally:
            try:
                os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
            except OSError:
                pass
            proc.wait()
        # resume: same queue, driver skips already-shot indices (sent in hello)
        with STATE.lock:
            STATE.done.clear()
            STATE.current = None


# ------------------------------------------------------------------ main

def main():
    ap = argparse.ArgumentParser(description="RetroZilla reftest runner (card 110)")
    ap.add_argument("--root", action="append", default=[])
    ap.add_argument("--max", type=int, default=0)
    ap.add_argument("--fast", action="store_true", help="first 40 tests (per-card gate)")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--json", default=None)
    ap.add_argument("--suite", help="suite name from tests/suites.json (uses expectations ratchet)")
    ap.add_argument("--update-expectations", action="store_true",
                    help="(re)write tests/expectations/<suite>.txt from this run")
    args = ap.parse_args()

    if not os.path.isfile(RETROZILLA):
        print("ERROR: build outputs missing (obj-linux-release/dist/bin/retrozilla)")
        return 2
    if shutil.which("import") is None or shutil.which("Xvfb") is None:
        print("ERROR: need ImageMagick 'import' and Xvfb")
        return 2

    if args.self_test:
        return self_test()

    canonical_root = None
    if args.suite:
        roots, limit, _pin, canonical_root = load_suite(args.suite)
        if args.suite == "css-flexbox-subset" and not args.fast:
            args.fast = True
        if limit:
            args.max = limit if not args.max else min(args.max, limit)
    else:
        roots = args.root or [os.path.join(PBROWSER, "tests", "reftests")]
    tests = discover(roots)
    # Card 180: expectation keys are stable across root locations: tests found
    # under the active suite root are keyed by canonical_root + relative path,
    # so $RZ_WPT_DIR runs ratchet against the same expectations file.
    keymap = {}
    if canonical_root:
        canon_rel = os.path.relpath(canonical_root, REPO).replace(os.sep, "/")
        for t in tests:
            keymap[t["path"]] = canon_rel + "/" + \
                os.path.relpath(t["path"], t["root"]).replace(os.sep, "/")
    if args.fast:
        tests = tests[:40]
    if args.max:
        tests = tests[:args.max]
    if not tests:
        print("no reftest pairs found under: %s" % ", ".join(roots))
        return 2

    tmp = tempfile.mkdtemp(prefix="rzreftest_")
    home = os.path.join(tmp, "home")
    os.makedirs(os.path.join(home, "prof"), exist_ok=True)
    xvfb, display = start_xvfb(VIEW_W, VIEW_H)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    STATE.tests = tests
    STATE.roots = sorted({t["root"] for t in tests})
    STATE.wpt_dir = wpt_dir()
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_address[1]

    # Build the shoot queue: test page + each reference page
    queue = []          # url paths
    entry = []          # (test_idx, role, ref_href)
    for ti, t in enumerate(tests):
        rel_test = os.path.relpath(t["path"], t["root"])
        queue.append(urllib.parse.quote(rel_test))
        entry.append((ti, "test", None))
        for rel, href in t["refs"]:
            ref_path = os.path.normpath(os.path.join(os.path.dirname(t["path"]), href))
            rel_ref = os.path.relpath(ref_path, t["root"])
            queue.append(urllib.parse.quote(rel_ref))
            entry.append((ti, rel, href))

    def shot_cb(idx):
        p = os.path.join(tmp, "shot_%05d.png" % idx)
        screenshot(display, p)
        return p

    STATE.shot_cb = shot_cb

    crashed = {}

    def on_crash(idx, why):
        crashed[idx] = why

    t0 = time.time()
    try:
        drive(queue, display, home, port, tmp, on_crash)
    finally:
        server.shutdown()
        stop_xvfb(xvfb)

    # decode shots
    imgs = {}
    for idx, p in list(STATE.shots.items()):
        if p and os.path.isfile(p):
            try:
                imgs[idx] = decode_png(p)
            except Exception:
                imgs[idx] = None

    # evaluate
    counts = {"PASS": 0, "FAIL": 0, "BLANK": 0, "ERROR": 0, "TIMEOUT": 0, "CRASH": 0}
    rows = []
    by_test = {}
    for idx, (ti, role, href) in enumerate(entry):
        by_test.setdefault(ti, []).append((idx, role, href))
    for ti, t in enumerate(tests):
        started = time.time()
        shots_t = by_test.get(ti, [])
        if any(crashed.get(i) for i, _, _ in shots_t):
            why = next(crashed[i] for i, _, _ in shots_t if i in crashed)
            counts[why] += 1
            rows.append((t["path"], why, "", 0.0))
            continue
        test_idx = next(i for i, role, _ in shots_t if role == "test")
        test_img = imgs.get(test_idx)
        if test_img is None:
            counts["ERROR"] += 1
            rows.append((t["path"], "ERROR", "test page shot missing/undecodable", 0.0))
            continue
        match_ok = False
        any_match_ref = False
        all_mismatch_ok = True
        blank = is_blank(test_img)
        details = []
        for i, role, href in shots_t:
            if role == "test":
                continue
            ref_img = imgs.get(i)
            if ref_img is None:
                details.append("%s:%s ref shot missing" % (role, href))
                continue
            if is_blank(ref_img) and blank:
                details.append("both blank")
                continue
            m, md, dp = compare_images(test_img, ref_img, t["fuzzy"])
            details.append("%s %s (maxdiff=%d diffpx=%d)" % (role, "MATCH" if m else "diff", md, dp))
            if role == "match":
                any_match_ref = True
                match_ok = match_ok or m
            else:
                all_mismatch_ok = all_mismatch_ok and not m
        if blank and all(is_blank(imgs.get(i) or (0, 0, b"")) for i, role, _ in shots_t if role != "test" and imgs.get(i)):
            counts["BLANK"] += 1
            rows.append((t["path"], "BLANK", "both sides render blank; flagged, not a pass", time.time() - started))
        elif any_match_ref and match_ok and all_mismatch_ok:
            counts["PASS"] += 1
            rows.append((t["path"], "PASS", "; ".join(details), time.time() - started))
        else:
            counts["FAIL"] += 1
            rows.append((t["path"], "FAIL", "; ".join(details), time.time() - started))

    for path, status, detail, secs in rows:
        print("%-7s %6.1fs %s %s" % (status, secs, os.path.relpath(path, REPO), detail))
    print("counts: %s total=%d wall=%.1fs" % (counts, len(rows), time.time() - t0))
    if args.json:
        with open(args.json, "w") as fh:
            json.dump([{"test": p, "status": s, "detail": d, "secs": sc}
                       for p, s, d, sc in rows], fh, indent=1)
    shutil.rmtree(tmp, ignore_errors=True)
    hard = counts["ERROR"] + counts["TIMEOUT"] + counts["CRASH"]
    rc = 0 if hard == 0 else 1
    if args.suite:
        violations = ratchet(rows, args.suite, update=args.update_expectations,
                             keymap=keymap)
        for v in violations:
            print("RATCHET FAIL: %s" % v)
        if violations:
            rc = 1
        if not os.path.isfile(expectations_path(args.suite)) and not args.update_expectations:
            print("NOT RUN  suite %r has no expectations file yet; run with --update-expectations" % args.suite)
            rc = 2
    return rc


def self_test():
    """Deliberately broken pair: test red, reference blue -> must report FAIL."""
    tmp = tempfile.mkdtemp(prefix="rzselftest_")
    root = os.path.join(tmp, "rt")
    os.makedirs(os.path.join(root, "input"))
    os.makedirs(os.path.join(root, "expected"))
    with open(os.path.join(root, "input", "t.html"), "w") as fh:
        fh.write('<!DOCTYPE html><html><head><link rel="match" href="../expected/ref.html">'
                 '</head><body><div style="width:100px;height:100px;background:rgb(255,0,0)"></div>'
                 '</body></html>')
    with open(os.path.join(root, "expected", "ref.html"), "w") as fh:
        fh.write('<!DOCTYPE html><html><body><div style="width:100px;height:100px;background:rgb(0,0,255)"></div></body></html>')
    rc = subprocess.run([sys.executable, os.path.abspath(__file__),
                         "--root", root, "--json", os.path.join(tmp, "r.json")],
                        capture_output=True, text=True)
    print(rc.stdout)
    try:
        rows = json.load(open(os.path.join(tmp, "r.json")))
        detected = any(r["status"] == "FAIL" for r in rows)
    except Exception:
        detected = False
    shutil.rmtree(tmp, ignore_errors=True)
    print("SELF-TEST: %s (broken pair %s)" % ("OK" if detected else "BROKEN",
                                              "detected as FAIL" if detected else "NOT detected"))
    return 0 if detected else 1


if __name__ == "__main__":
    sys.exit(main())
