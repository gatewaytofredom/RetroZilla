#!/usr/bin/env python3
"""RetroZilla opt-in real-site scoreboard (kanban cards 115, 152).

Loads each URL in tests/sites.txt in a fresh browser profile under Xvfb,
takes screenshots, records crash status (and a gdb backtrace when the
browser dies), and writes everything OUTSIDE the source tree under
/tmp/rz-scoreboard/<timestamp>/. Each run is compared with the previous
one. Live sites change; this informs priorities and never gates merges.

Card 152 (v2) telemetry recorded per site:
  - mean / stddev / entropy / coverage of the final screenshot, computed
    over the browser window only (the root shot is cropped past the black
    Xvfb surround). coverage is the fraction of pixels differing from the
    modal pixel value (0.0 = uniform frame). A dark-mode render has a low
    mean but high coverage and is reported as OK with "dark": true; only
    a uniform frame (coverage ~ 0) is tagged BLANK.
  - load_ms: wall-clock time until the render stabilizes (two
    consecutive probe screenshots within a small pixel-diff budget),
    our proxy for window onload completion time. None if the frame
    never settles within --wait seconds.
  - js_errors: count of JavaScript error/warning lines in the browser
    log (the throwaway profile gets a user.js enabling showInConsole
    and strict reporting).
  - tag: INTERSTITIAL for known external anti-bot interstitials
    (reddit.com) or when the log carries anti-bot challenge markers.

Usage:
  python3 scripts/site_scoreboard.py [--sites FILE] [--out DIR]
                                      [--wait SECONDS] [--only SUBSTR]
"""

import argparse
import datetime
import glob
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import time
from urllib.parse import urlparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.environ.get("RZ_BIN_DIR") or os.path.join(ROOT, "obj-linux-release", "dist", "bin")
RETROZILLA = os.path.join(BIN, "retrozilla")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
SITES = os.path.join(ROOT, "tests", "sites.txt")

VIEW_W, VIEW_H = 1024, 768

# RetroZilla GTK2 chrome margins inside the trimmed browser window:
# menu/toolbar/tab/URL bar at top (~135px), status bar at bottom (~25px),
# thin border on left (2px), and vertical scrollbar on right (18px).
CHROME_TOP = 135
CHROME_BOTTOM = 25
CHROME_LEFT = 2
CHROME_RIGHT = 18

# Known external anti-bot interstitial hosts (not engine layout bugs).
INTERSTITIAL_HOSTS = {
    "www.reddit.com": "reddit shreddit anti-bot challenge shell",
    "old.reddit.com": "reddit logged-out interstitial shell",
}
INTERSTITIAL_MARKERS = ("shreddit", "just a moment", "are you a robot",
                        "anti-bot", "challenge-platform", "perimeterx",
                        "access denied")

# Classification thresholds.
BLANK_COVERAGE = 0.005      # coverage below this means a uniform frame
DARK_MEAN = 0.5             # mean below this with real coverage = dark mode
STABLE_AE_FRACTION = 0.001  # differing-pixel budget for a stable frame
STABLE_AE_MIN = 64
STABLE_RUNS = 2             # consecutive stable diffs before load is "done"
SHOT_INTERVAL = 2.0         # seconds between probe screenshots

JS_ERROR_RE = re.compile(
    r"JavaScript (?:error|warning)|SyntaxError|TypeError|ReferenceError|"
    r"RangeError|URIError|EvalError|uncaught exception|"
    r"^\S+\[\S+\]: file \S+, line \d+:",
    re.IGNORECASE)


def load_sites(path, only):
    sites = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if only and only not in line:
                continue
            sites.append(line)
    return sites


def ensure_profile_prefs(display, home):
    """Create the RetroZilla default profile under home and drop user.js in its
    .retrozilla/default/*.slt/ directory (SeaMonkey ignores -profile <dir>)."""
    env = dict(os.environ, HOME=home, DISPLAY=display,
               MOZILLA_FIVE_HOME=BIN, LD_LIBRARY_PATH=BIN)
    subprocess.run([RUN_MOZILLA, RETROZILLA, "-CreateProfile", "default"],
                   env=env, cwd=home, timeout=30,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    slts = glob.glob(os.path.join(home, ".retrozilla", "default", "*.slt"))
    if not slts:
        prof = os.path.join(home, "prof")
        os.makedirs(prof, exist_ok=True)
        slts = [prof]
    for slt in slts:
        with open(os.path.join(slt, "user.js"), "w") as f:
            f.write('user_pref("javascript.options.showInConsole", true);\n')
            f.write('user_pref("javascript.options.strict", false);\n')
            f.write('user_pref("browser.dom.window.dump.enabled", true);\n')


def launch(display, home, url, log_path, js_log_path=None):
    env = dict(os.environ, HOME=home, DISPLAY=display,
               MOZILLA_FIVE_HOME=BIN, LD_LIBRARY_PATH=BIN)
    if js_log_path:
        env["NSPR_LOG_MODULES"] = "JSDiagnostics:2,sync"
        env["NSPR_LOG_FILE"] = js_log_path
    log = open(log_path, "wb")
    proc = subprocess.Popen([RUN_MOZILLA, RETROZILLA, "-no-remote",
                             "-P", "default",
                             "-width", str(VIEW_W), "-height", str(VIEW_H),
                             url],
                            env=env, stdout=log, stderr=subprocess.STDOUT,
                            cwd=home, preexec_fn=os.setsid)
    return proc, log


def screenshot(display, path):
    env = dict(os.environ, DISPLAY=display)
    subprocess.run(["import", "-window", "root", "png:" + path],
                   env=env, timeout=30, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def image_stats(path):
    """mean/stddev/entropy plus non-uniform pixel coverage for one shot.

    Stats are computed on the browser window only: the root screenshot is
    first cropped with `-bordercolor black -trim`, because under Xvfb the
    black root window surrounds the (smaller) browser window and would
    otherwise dominate every metric. coverage = 1 - (modal gray-level
    count / total pixels), so 0.0 is a perfectly uniform (blank) frame
    and values near 1.0 are busy renders.
    """
    stats = {"mean": None, "stddev": None, "entropy": None, "coverage": None}
    trimmed = path + ".trim.png"
    cropped = path + ".crop.png"
    try:
        subprocess.run(["convert", path, "-bordercolor", "black", "-trim",
                        "+repage", trimmed],
                       timeout=30, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
    except Exception:
        pass
    target = trimmed if os.path.exists(trimmed) else path
    try:
        dims = subprocess.check_output(
            ["identify", "-format", "%w %h", target],
            timeout=30, stderr=subprocess.DEVNULL, text=True).split()
        if len(dims) == 2:
            w, h = int(dims[0]), int(dims[1])
            cw = w - CHROME_LEFT - CHROME_RIGHT
            ch = h - CHROME_TOP - CHROME_BOTTOM
            if cw > 50 and ch > 50:
                subprocess.run(
                    ["convert", target, "-crop",
                     "%dx%d+%d+%d" % (cw, ch, CHROME_LEFT, CHROME_TOP),
                     "+repage", cropped],
                    timeout=30, stdout=subprocess.DEVNULL,
                    stderr=subprocess.DEVNULL)
                if os.path.exists(cropped):
                    target = cropped
    except Exception:
        pass
    try:
        out = subprocess.check_output(
            ["identify", "-format",
             "%[fx:mean] %[fx:standard_deviation] %[entropy]", target],
            timeout=30, stderr=subprocess.DEVNULL, text=True)
        mean, stddev, entropy = out.split()
        stats["mean"] = float(mean)
        stats["stddev"] = float(stddev)
        stats["entropy"] = float(entropy)
    except Exception:
        pass
    try:
        hist = subprocess.check_output(
            ["convert", target, "-colorspace", "gray", "-depth", "8",
             "-format", "%c", "histogram:info:-"],
            timeout=30, stderr=subprocess.DEVNULL, text=True)
        total = 0
        modal = 0
        for line in hist.splitlines():
            m = re.match(r"\s*(\d+):", line)
            if not m:
                continue
            n = int(m.group(1))
            total += n
            if n > modal:
                modal = n
        if total > 0:
            stats["coverage"] = 1.0 - (float(modal) / total)
    except Exception:
        pass
    finally:
        for tmp in (trimmed, cropped):
            if os.path.exists(tmp):
                try:
                    os.remove(tmp)
                except OSError:
                    pass
    return stats


def pixel_diff_count(a, b):
    """Number of pixels differing between two screenshots (IM 'AE')."""
    try:
        proc = subprocess.run(["compare", "-metric", "AE", a, b, "null:"],
                              timeout=30, stdout=subprocess.DEVNULL,
                              stderr=subprocess.PIPE, text=True)
        return int(proc.stderr.strip().split()[0])
    except Exception:
        return None


def count_js_errors(log_path):
    n = 0
    try:
        with open(log_path, errors="replace") as f:
            for line in f:
                if JS_ERROR_RE.search(line):
                    n += 1
    except OSError:
        pass
    return n


def interstitial_reason(url, log_path):
    """Reason string when the site is a known anti-bot interstitial, else None."""
    host = urlparse(url).hostname or ""
    if host in INTERSTITIAL_HOSTS:
        return INTERSTITIAL_HOSTS[host]
    try:
        with open(log_path, errors="replace") as f:
            low = f.read(262144).lower()
        for marker in INTERSTITIAL_MARKERS:
            if marker in low:
                return "anti-bot marker in log: " + marker
    except OSError:
        pass
    return None


def crash_backtrace(display, home, url, log_path):
    """Re-run one crashed site under gdb to capture top stack frames."""
    env = dict(os.environ, HOME=home, DISPLAY=display,
               MOZILLA_FIVE_HOME=BIN, LD_LIBRARY_PATH=BIN)
    log = open(log_path, "wb")
    binary = os.path.join(BIN, "retrozilla-bin")
    if not os.path.exists(binary):
        binary = RETROZILLA
    cmd = ["gdb", "-batch", "-ex", "run", "-ex", "bt 12", "-ex", "quit",
           "--args", binary, "-no-remote", "-profile",
           os.path.join(home, "prof2"), url]
    try:
        subprocess.run(cmd, env=env, cwd=home, stdout=log,
                       stderr=subprocess.STDOUT, timeout=180)
    except subprocess.TimeoutExpired:
        pass
    finally:
        log.close()
    frames = []
    try:
        with open(log_path, errors="replace") as f:
            for line in f:
                if line.startswith("#") and len(frames) < 12:
                    frames.append(line.strip())
    except OSError:
        pass
    return frames


def kill_tree(proc):
    if proc is None or proc.poll() is not None:
        return
    try:
        os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
    except (ProcessLookupError, PermissionError):
        pass
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass


def run_site(display, url, outdir, wait):
    name = "".join(c if c.isalnum() else "-" for c in url)[:60]
    home = os.path.join(outdir, "home-" + name)
    os.makedirs(home, exist_ok=True)
    ensure_profile_prefs(display, home)
    shot = os.path.join(outdir, name + ".png")
    log_path = os.path.join(outdir, name + ".log")
    js_log_path = os.path.join(outdir, name + ".js.log")
    proc, log = launch(display, home, url, log_path, js_log_path=js_log_path)
    crashed = False
    rc = None
    load_ms = None
    stable_run = 0
    prev_shot = None
    probe_a = os.path.join(outdir, name + ".probe-a.png")
    probe_b = os.path.join(outdir, name + ".probe-b.png")
    start = time.time()
    deadline = start + wait
    next_shot = start + SHOT_INTERVAL
    stable_budget = max(STABLE_AE_MIN, int(STABLE_AE_FRACTION * VIEW_W * VIEW_H))
    try:
        while time.time() < deadline:
            rc = proc.poll()
            if rc is not None:
                crashed = True
                break
            now = time.time()
            if now >= next_shot:
                cur = probe_b if prev_shot == probe_a else probe_a
                screenshot(display, cur)
                if prev_shot is not None and os.path.exists(cur):
                    ae = pixel_diff_count(prev_shot, cur)
                    if ae is not None and ae <= stable_budget:
                        stable_run += 1
                        if stable_run >= STABLE_RUNS and load_ms is None:
                            load_ms = int((now - start) * 1000)
                    else:
                        stable_run = 0
                prev_shot = cur
                next_shot = now + SHOT_INTERVAL
            time.sleep(1)
        if not crashed:
            if prev_shot is not None and os.path.exists(prev_shot):
                shutil.copyfile(prev_shot, shot)
            else:
                screenshot(display, shot)
    finally:
        rc = proc.poll()
        kill_tree(proc)
        log.close()
    if os.path.exists(js_log_path):
        try:
            with open(js_log_path, "rb") as jf, open(log_path, "ab") as lf:
                data = jf.read()
                if data:
                    lf.write(b"\n--- JSDiagnostics ---\n")
                    lf.write(data)
        except OSError:
            pass
    if crashed and rc is None:
        rc = proc.returncode
    status = "CRASH" if crashed else "OK"
    entry = {"url": url, "status": status, "exit": rc, "shot": name + ".png",
             "log": name + ".log", "stack": [], "load_ms": load_ms,
             "js_errors": count_js_errors(log_path)}
    if os.path.exists(shot):
        stats = image_stats(shot)
        entry.update(stats)
        cov = stats["coverage"]
        if not crashed and cov is not None:
            if cov < BLANK_COVERAGE:
                # Uniform frame: blank white OR solid dark; not a render.
                entry["status"] = "BLANK"
            elif stats["mean"] is not None and stats["mean"] < DARK_MEAN:
                # Low mean but non-uniform: a dark-mode render, not blank.
                entry["dark"] = True
    reason = interstitial_reason(url, log_path)
    if reason:
        entry["tag"] = "INTERSTITIAL"
        entry["tag_reason"] = reason
    if crashed:
        bt_log = os.path.join(outdir, name + ".gdb.log")
        entry["stack"] = crash_backtrace(display, home, url, bt_log)
        entry["gdb_log"] = name + ".gdb.log"
    return entry


def previous_run(out_root, current):
    runs = sorted(d for d in glob.glob(os.path.join(out_root, "*"))
                  if os.path.isdir(d)
                  and os.path.realpath(d) != os.path.realpath(os.path.join(out_root, current))
                  and os.path.exists(os.path.join(d, "results.json")))
    return runs[-1] if runs else None


def fmt(value, spec):
    return spec % value if value is not None else "-"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sites", default=SITES)
    ap.add_argument("--out", default="/tmp/rz-scoreboard")
    ap.add_argument("--wait", type=int, default=20, help="seconds per site")
    ap.add_argument("--only", default=None, help="substring filter on URL")
    args = ap.parse_args()

    if not os.path.exists(RETROZILLA):
        print("ERROR: build outputs missing (%s)" % RETROZILLA)
        return 2
    sites = load_sites(args.sites, args.only)
    if not sites:
        print("ERROR: no sites matched")
        return 2

    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d-%H%M%S")
    outdir = os.path.join(args.out, stamp)
    os.makedirs(outdir, exist_ok=True)
    latest = os.path.join(args.out, "latest")
    if os.path.islink(latest) or os.path.exists(latest):
        os.remove(latest)
    os.symlink(stamp, latest)

    display = ":%d" % (90 + os.getpid() % 100)
    xvfb = subprocess.Popen(["Xvfb", display, "-screen", "0",
                             "%dx%dx24" % (VIEW_W, VIEW_H)],
                            stdout=subprocess.DEVNULL,
                            stderr=subprocess.DEVNULL)
    results = []
    try:
        time.sleep(2)
        for i, url in enumerate(sites):
            print("[%d/%d] %s" % (i + 1, len(sites), url), flush=True)
            results.append(run_site(display, url, outdir, args.wait))
    finally:
        xvfb.terminate()
        try:
            xvfb.wait(timeout=10)
        except subprocess.TimeoutExpired:
            xvfb.kill()

    summary = {"stamp": stamp, "sites": results}
    with open(os.path.join(outdir, "results.json"), "w") as f:
        json.dump(summary, f, indent=1)

    prev = previous_run(args.out, stamp)
    prev_map = {}
    if prev:
        with open(os.path.join(prev, "results.json")) as f:
            prev_map = {s["url"]: s for s in json.load(f)["sites"]}

    header = ("%-46s %-7s %-6s %-6s %6s %7s %8s %6s  %s")
    print("\n" + header % ("URL", "NOW", "PREV", "CHANGE", "COV", "ENTROPY",
                           "LOAD_MS", "JSERR", "TAG"))
    for s in results:
        p = prev_map.get(s["url"])
        pstat = p["status"] if p else "-"
        change = "" if not p else ("same" if p["status"] == s["status"] else "CHANGED")
        print(header % (s["url"][:46], s["status"], pstat, change,
                        fmt(s.get("coverage"), "%.4f"), fmt(s.get("entropy"), "%.3f"),
                        fmt(s.get("load_ms"), "%d"), s.get("js_errors", 0),
                        s.get("tag", "")))
        if s["status"] == "CRASH" and s["stack"]:
            for fr in s["stack"][:5]:
                print("    " + fr)
        if s.get("dark"):
            print("    dark-mode render (mean %.3f, coverage %.4f)" %
                  (s.get("mean") or 0.0, s.get("coverage") or 0.0))
        if s.get("tag"):
            print("    %s: %s" % (s["tag"], s.get("tag_reason", "")))
    print("\nartifacts: %s" % outdir)
    if prev:
        print("compared with: %s" % prev)
    return 0


if __name__ == "__main__":
    sys.exit(main())
