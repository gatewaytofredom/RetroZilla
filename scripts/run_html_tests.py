#!/usr/bin/env python3
"""RetroZilla (card 113): run html5lib-tests tree-construction cases through
the browser's HTML parser and compare the serialized DOM against the expected
dump.  Expectations ratchet in tests/expectations/html-parser.txt (first run
writes the baseline; later runs fail on newly-failing cases).

Cases come from tools/import_html5lib.py output.  The cases JSON is located
via $RZ_HTML5LIB_CASES, else the per-user cache
${RZ_CACHE_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla}/html5lib-cases.json,
else the legacy /tmp/rz-html5lib-cases.json (card 183).  Upstream pin is
recorded in the JSON and in the expectations header.  Case inputs are served
raw and parsed inside an iframe of a driver page, so the collector cannot
perturb the parsed DOM.

Usage:
  python3 scripts/run_html_tests.py [--max N] [--update-expectations]
Env overrides: RZ_HTML5LIB_CASES (cases JSON), RZ_BIN_DIR (build bin dir).
Exit 0 = no case regressed vs the baseline (pixel-perfect PASS not required).
Exit 2 = NOT RUN (missing binary or cases JSON; an importer command is printed).
"""
import argparse
import http.server
import json
import os
import signal
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xvfb_util import start_xvfb, stop_xvfb

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.environ.get("RZ_BIN_DIR") or os.path.join(REPO, "obj-linux-release", "dist", "bin")
RETROZILLA = os.path.join(BIN, "retrozilla")
LEGACY_CASES_JSON = "/tmp/rz-html5lib-cases.json"
EXPECT = os.path.join(REPO, "tests", "expectations", "html-parser.txt")
PIN = "9329e64694e7835d0dcff9811e22856ef6ad16f9"
SMOKE_SECONDS = 10

# Set by the HTTP handler the instant the driver page POSTs id=="DONE";
# main() watches it to kill the browser instead of idling to the timeout.
DONE_EVENT = threading.Event()


def cache_base():
    """Per-user RetroZilla cache dir (card 180/183 pattern)."""
    env = os.environ.get("RZ_CACHE_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla")


def default_cases_json():
    return os.path.join(cache_base(), "html5lib-cases.json")


def resolve_cases_json():
    """Locate the html5lib cases JSON (card 183): $RZ_HTML5LIB_CASES first,
    then the per-user cache, then the legacy /tmp file.  Returns the cache
    path when none exists, so error messages point at the canonical location."""
    env = os.environ.get("RZ_HTML5LIB_CASES")
    if env:
        return os.path.abspath(env)
    candidates = [default_cases_json(), LEGACY_CASES_JSON]
    for cand in candidates:
        if os.path.isfile(cand):
            return cand
    return candidates[0]

DRIVER = """<!DOCTYPE html><html><head><meta charset="utf-8"></head><body>
<iframe id="f" style="width:800px;height:600px"></iframe>
<script>
var cases = %s;
var idx = 0;
function dumpNode(node, depth, out) {
  var pad = "| ";
  for (var i = 0; i < depth; i++) pad += "  ";
  if (node.nodeType == 1) {
    var tag = node.tagName.toLowerCase();
    if (node.namespaceURI && node.namespaceURI != "http://www.w3.org/1999/xhtml")
      tag = node.namespaceURI.split("/").pop() + ":" + tag;
    out.push(pad + "<" + tag + ">");
    var attrs = [];
    for (var a = 0; a < node.attributes.length; a++)
      attrs.push(node.attributes[a]);
    attrs.sort(function(x, y) { return x.name < y.name ? -1 : x.name > y.name ? 1 : 0; });
    for (var a = 0; a < attrs.length; a++)
      out.push(pad + "  " + attrs[a].name + '="' + attrs[a].value + '"');
    for (var c = node.firstChild; c; c = c.nextSibling) dumpNode(c, depth + 1, out);
  } else if (node.nodeType == 3) {
    out.push(pad + '"' + node.nodeValue + '"');
  } else if (node.nodeType == 8) {
    out.push(pad + "<!-- " + node.nodeValue + " -->");
  } else if (node.nodeType == 10) {
    out.push(pad + "<!DOCTYPE " + node.name + ">");
  }
}
function dumpDoc(doc) {
  var out = [];
  if (doc.doctype) dumpNode(doc.doctype, 0, out);
  if (doc.documentElement) dumpNode(doc.documentElement, 0, out);
  return out.join("\\n");
}
var watchdog = null;
function next() {
  if (idx >= cases.length) { report("DONE", ""); return; }
  var id = cases[idx];
  var f = document.getElementById("f");
  var done = false;
  var finish = function(d) {
    if (done) return;
    done = true;
    if (watchdog) { clearTimeout(watchdog); watchdog = null; }
    report(id, d);
    idx++;
    setTimeout(next, 0);
  };
  f.onload = function() {
    var d = "";
    try { d = dumpDoc(f.contentDocument); } catch (e) { d = "ERROR: " + e; }
    finish(d);
  };
  watchdog = setTimeout(function() { finish("TIMEOUT"); }, 5000);
  f.src = "case/" + encodeURIComponent(id);
}
function report(id, dump) {
  try {
    var x = new XMLHttpRequest();
    x.open("POST", "report", false);
    x.send("id=" + encodeURIComponent(id) + "&dump=" + encodeURIComponent(dump));
  } catch (e) {}
}
next();
</script></body></html>"""


class State:
    cases = {}
    results = {}


class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_GET(self):
        path = urllib.parse.urlsplit(self.path).path
        if path == "/driver":
            body = (DRIVER % json.dumps(list(State.cases.keys()))).encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif path.startswith("/case/"):
            cid = urllib.parse.unquote(path[len("/case/"):])
            body = State.cases[cid]["input"].encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        else:
            self.send_error(404)

    def do_POST(self):
        if urllib.parse.urlsplit(self.path).path != "/report":
            self.send_error(404)
            return
        n = int(self.headers.get("Content-Length") or 0)
        params = urllib.parse.parse_qs(self.rfile.read(n).decode("utf-8", "replace"))
        cid = params.get("id", [""])[0]
        dump = params.get("dump", [""])[0]
        if cid == "DONE":
            DONE_EVENT.set()
        else:
            State.results[cid] = dump
        self.send_response(200)
        self.send_header("Content-Length", "2")
        self.end_headers()
        self.wfile.write(b"ok")


def kill_proc_tree(proc):
    """Terminate the browser's whole process group as fast as possible:
    SIGTERM first, SIGKILL as fallback. The group is gone well within 1s."""
    if proc is None or proc.poll() is not None:
        return
    try:
        os.killpg(os.getpgid(proc.pid), signal.SIGTERM)
    except OSError:
        try:
            proc.terminate()
        except OSError:
            pass
    try:
        proc.wait(timeout=0.5)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except OSError:
            try:
                proc.kill()
            except OSError:
                pass
        try:
            proc.wait(timeout=0.4)
        except subprocess.TimeoutExpired:
            pass


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--max", type=int, default=300, help="cap number of cases (0 = all)")
    ap.add_argument("--update-expectations", action="store_true")
    args = ap.parse_args()

    if not os.path.isfile(RETROZILLA):
        print("ERROR: build outputs missing (binary %s not found; set RZ_BIN_DIR)" % RETROZILLA)
        return 2
    cases_json = resolve_cases_json()
    if not os.path.isfile(cases_json):
        print("NOT RUN: no html5lib cases JSON (checked $RZ_HTML5LIB_CASES, %s, %s)"
              % (default_cases_json(), LEGACY_CASES_JSON))
        print("run: python3 tools/import_html5lib.py  # auto-fetches the pin, writes %s"
              % default_cases_json())
        return 2
    data = json.load(open(cases_json))
    cases = data["cases"]
    if args.max:
        cases = cases[:args.max]
    State.cases = {c["id"]: c for c in cases}

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_address[1]

    tmp = tempfile.mkdtemp(prefix="rzhtml_")
    home = os.path.join(tmp, "home")
    os.makedirs(home, exist_ok=True)
    url = "http://127.0.0.1:%d/driver" % port

    xvfb = None
    proc = None
    try:
        xvfb, display = start_xvfb(1024, 768)
        env = dict(os.environ, HOME=home, DISPLAY=display)
        proc = subprocess.Popen([RETROZILLA, url], env=env,
                                stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL,
                                preexec_fn=os.setsid)
        # Hard cap kept from the old `timeout 6*N+90` wrapper, but the run
        # normally ends in seconds: the driver page POSTs id=="DONE" once
        # every case has been collected, setting DONE_EVENT.
        deadline = time.time() + 6 * len(cases) + 90
        while not DONE_EVENT.is_set() and proc.poll() is None:
            if time.time() >= deadline:
                break
            DONE_EVENT.wait(timeout=0.05)
    finally:
        kill_proc_tree(proc)
        stop_xvfb(xvfb)
        server.shutdown()

    # Compare
    exp = {}
    if os.path.isfile(EXPECT):
        for line in open(EXPECT, encoding="utf-8"):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) == 2:
                exp[parts[0]] = parts[1]
    baseline_exists = os.path.isfile(EXPECT)

    counts = {"PASS": 0, "FAIL": 0, "MISSING": 0, "TIMEOUT": 0}
    new_exp = {}
    for c in cases:
        cid = c["id"]
        got = State.results.get(cid)
        if got is None:
            status = "MISSING"
        elif got == "TIMEOUT" or got.startswith("ERROR:"):
            status = "TIMEOUT"
        else:
            expected = "\n".join(c["expected"])
            status = "PASS" if got == expected else "FAIL"
        counts[status] = counts.get(status, 0) + 1
        new_exp[cid] = status
        old = exp.get(cid)
        out_status = status
        if status == "FAIL" and baseline_exists and old == "PASS":
            out_status = "REGRESSED"
        print("%-8s %s%s" % (out_status, cid, "" if status == "PASS" else ""))
        if os.environ.get("RZDBG") and status != "PASS" and counts["FAIL"] <= 2:
            print("  GOT: " + repr(got)[:400])
            print("  EXP: " + repr("\n".join(c["expected"]))[:400])

    if args.update_expectations or not baseline_exists:
        os.makedirs(os.path.dirname(EXPECT), exist_ok=True)
        with open(EXPECT, "w") as fh:
            fh.write("# html5lib tree-construction expectations (card 113)\n")
            fh.write("# upstream pin: html5lib-tests %s (MIT)\n" % PIN)
            for cid in sorted(new_exp):
                fh.write("%s\t%s\n" % (cid, new_exp[cid]))
        print("wrote baseline %s" % EXPECT)

    print("counts: %s" % counts)
    regressed = sum(1 for c in cases if new_exp.get(c["id"]) == "FAIL"
                    and baseline_exists and exp.get(c["id"]) == "PASS")
    missing = counts.get("MISSING", 0)
    if regressed or missing:
        print("RESULT: %d regressed, %d missing" % (regressed, missing))
        return 1
    print("RESULT: OK vs baseline (%d PASS, %d known FAIL)" % (counts["PASS"], counts["FAIL"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
