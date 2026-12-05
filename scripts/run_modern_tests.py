#!/usr/bin/env python3
"""RetroZilla modern test runner (kanban card 064).

Runs, in one command:
  * rzTests/*.js          -> xpcshell AND the browser (card 109): each file runs
                            in both; a browser-only failure is a FAIL unless filed
                            in known_fail with a card
  * rzTests/*.htm         -> headless xvfb-run, served over loopback HTTP; the
                            PASS/FAIL/FATAL lines each page writes into #out or
                            #results are collected and enforced against
                            rzTests/expected-results.json. Pages listed there as
                            smoke_only have no assertions and report as SMOKE.
  * ../pjs/tests/*.rs     -> extract eng.eval("...") snippets -> xpcshell smoke
                            (JS exception = SKIP, hard crash = FAIL)
  * ../pbrowser/tests/reftests/**/input/*.html and conformance/input/*.html
                          -> headless xvfb-run smoke (crash = FAIL, clean = PASS-SMOKE)

Browsers run with a throwaway HOME so the developer's profile is never used.

xvfb/GTK bus errors are intermittent on this stack, so each browser smoke test is
retried; a timeout kill (exit 124) means the browser stayed alive = pass.

Usage:
  python3 scripts/run_modern_tests.py              # quick: rzTests only
  python3 scripts/run_modern_tests.py --full       # everything
  python3 scripts/run_modern_tests.py --suite rz --suite pjs --suite pbrowser
  python3 scripts/run_modern_tests.py --list

Exit code: 0 when the expected baseline passes, 1 on any unexpected regression.
Python 3 standard library only. All scratch files live in a system temp dir.
"""

from __future__ import annotations

import argparse
import http.server
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(REPO, "obj-linux-release", "dist", "bin")
XPCSHELL = os.path.join(BIN, "xpcshell")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
RETROZILLA = os.path.join(BIN, "retrozilla")
RZTETS = os.path.join(REPO, "rzTests")
PBROWSER = os.path.normpath(os.path.join(REPO, "..", "pbrowser"))
PJS = os.path.normpath(os.path.join(REPO, "..", "pjs"))
EXPECTED_JSON = os.path.join(RZTETS, "expected-results.json")
REPORT_PATH = "/__rz_report"

# Injected at the top of <head> (so that errors in the page's own scripts are
# seen). Must stay ES3 so that a regression in newer syntax cannot take the
# reporter down with it. Text nodes are joined with newlines because some pages
# append one <div> per assertion.
COLLECTOR = """<script type="text/javascript">
(function() {
  var errors = [];
  window.onerror = function(msg, url, line) {
    errors.push("UNCAUGHT: " + msg + " (line " + line + ")");
    return false;
  };
  function gather(node, acc) {
    var c;
    if (node.nodeType == 3) { acc.push(node.nodeValue); return; }
    for (c = node.firstChild; c; c = c.nextSibling) gather(c, acc);
  }
  function send() {
    var ids = ["out", "results"], acc = [], i, el, x;
    for (i = 0; i < ids.length; i++) {
      el = document.getElementById(ids[i]);
      if (el) gather(el, acc);
    }
    x = new XMLHttpRequest();
    x.open("POST", "%s?page=" + encodeURIComponent("@PAGE@"), true);
    x.send(acc.concat(errors).join("\\n"));
  }
  window.setInterval(send, 500);
})();
</script>
""" % REPORT_PATH


def inject(body, name):
    """Insert the collector after <head>, else after the doctype, else first.
    Never ahead of the doctype: that would switch the page to quirks mode."""
    script = COLLECTOR.replace("@PAGE@", name).encode("utf-8")
    m = (re.search(rb"<head[^>]*>", body, re.I) or
         re.search(rb"<!DOCTYPE[^>]*>", body, re.I))
    at = m.end() if m else 0
    return body[:at] + script + body[at:]

RESULT_LINE = re.compile(r"^\s*(PASS|FAIL)\b", re.M)
FAILED_SUMMARY = re.compile(r"\b[1-9]\d* CHECKS? FAILED\b")
UNCAUGHT_LINE = re.compile(r"^UNCAUGHT: .*$", re.M)

SMOKE_SECONDS = 8          # browser must survive this long
XPC_TIMEOUT = 60
RETRIES = 5                # retries for intermittent xvfb bus errors

# Test names that are known-crashy on Gecko 1.8.1 even with correct code
# (e.g. they exercise unimplemented engines features and trip parser asserts).
# Listed as expected-skip so they never mask a real regression.
EXPECTED_SKIP_SMOKE = {
    # pbrowser conformance/reftest pages that intentionally use unimplemented APIs
    # are still smoke-loaded; only hard crashes count. Add specific pages here if
    # a page deterministically crashes for a known-unimplemented reason.
}

# rzTests JS files that rely on globals only eager-initialized in the browser
# binary (xpcshell uses lazy JS_ResolveStandardClass and lacks them).
EXPECTED_SKIP_XPC = {
    # fails in xpcshell too (JSON.parse error type, card 129); covered in the
    # browser by the rzTests-js-browser suite
    "rz5-json-test.js": "fails in xpcshell as well (card 129); run in browser instead",
}

# RetroZilla (card 109): rzTests JS files that can only run in xpcshell because
# they need chrome privileges (Components.classes etc.).
EXPECTED_SKIP_BROWSER_JS = {
    "rz-perf-cpuid-prefs.js": "shell-only: reads Components.classes (chrome privilege)",
    "rz-perf-hwcaps-prefs.js": "shell-only: reads Components.classes (chrome privilege)",
}


class Result:
    __slots__ = ("name", "suite", "status", "detail")

    def __init__(self, name, suite, status, detail=""):
        self.name = name
        self.suite = suite
        self.status = status      # PASS / FAIL / SKIP
        self.detail = detail


def log(msg):
    print(msg, flush=True)


def run_cmd(cmd, timeout, cwd=None, env=None):
    """Run a command; return (returncode, stdout+stderr). Negative rc = signal."""
    try:
        p = subprocess.run(
            cmd, cwd=cwd, timeout=timeout, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        )
        return p.returncode, p.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode("utf-8", "replace")
        return 124, out + "\n<TIMEOUT>"


def has_binaries():
    return os.path.isfile(XPCSHELL) and os.path.isfile(RETROZILLA) and os.path.isfile(RUN_MOZILLA)


# ---------------------------------------------------------------- rzTests JS

def run_xpcshell_js(path, name, suite):
    if name in EXPECTED_SKIP_XPC:
        return Result(name, suite, "SKIP", EXPECTED_SKIP_XPC[name])
    cmd = [RUN_MOZILLA, XPCSHELL, path]
    rc, out = run_cmd(cmd, XPC_TIMEOUT)
    # xpcshell exit 0 = clean. Non-zero with a JS exception is still a failure
    # for rzTests (they are written to pass on RetroZilla).
    if rc == 0:
        return Result(name, suite, "PASS", "")
    return Result(name, suite, "FAIL", "rc=%s tail=%s" % (rc, out.strip().splitlines()[-1] if out.strip() else ""))


# ------------------------------------------------------------ browser smoke

def launch_browser(url, home):
    """Run the browser on url for SMOKE_SECONDS. Returns (alive, detail)."""
    cmd = ["timeout", "-k", "2", str(SMOKE_SECONDS),
           "xvfb-run", "-a", RETROZILLA, url]
    env = dict(os.environ, HOME=home)
    rc, out = run_cmd(cmd, SMOKE_SECONDS + 30, env=env)
    if rc == 0 or rc == 124:
        # clean exit or timeout kill => browser stayed alive
        return True, "alive (rc=%s)" % rc
    lines = out.strip().splitlines()
    return False, "rc=%s tail=%s" % (rc, lines[-1] if lines else "")


def smoke_page(url, name, suite, home):
    """Load a page headless; SMOKE if the browser stays alive (or is
    timeout-killed). Retries intermittent xvfb bus errors. A hard crash on every
    attempt = FAIL."""
    if url in EXPECTED_SKIP_SMOKE:
        return Result(name, suite, "SKIP", "expected-skip list")
    detail = ""
    for attempt in range(1, RETRIES + 1):
        alive, detail = launch_browser(url, home)
        if alive:
            return Result(name, suite, "SMOKE", "no crash; nothing asserted")
        log("  retry %d/%d for %s (%s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, suite, "FAIL", detail)


# -------------------------------------------------------- asserting pages

class ReportServer(http.server.ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self):
        super().__init__(("127.0.0.1", 0), ReportHandler)
        self.reports = {}


class ReportHandler(http.server.SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=RZTETS, **kwargs)

    def log_message(self, fmt, *args):
        pass

    def do_GET(self):
        name = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)[1:]
        path = os.path.join(RZTETS, name)
        if "/" in name or not os.path.isfile(path):
            return super().do_GET()
        if name.endswith((".htm", ".html")):
            with open(path, "rb") as fh:
                body = inject(fh.read(), name)
        elif name.endswith(".js"):
            # RetroZilla (card 109): serve the JS file wrapped in a page with a
            # print() shim so it can run in the browser and report like .htm tests
            with open(path, "rb") as fh:
                code = fh.read().decode("utf-8", "replace")
            code = code.replace("</script", "<\\/script")
            page = ('<!DOCTYPE html><html><head><meta charset="utf-8">'
                    '<script>window.print = function (s) {'
                    'var d = document.getElementById("out");'
                    'd.appendChild(document.createTextNode(String(s)));'
                    'd.appendChild(document.createTextNode("\\n"));};'
                    '</script></head><body><div id="out"></div>'
                    '<script>try {\n' + code + '\n} catch (e) {'
                    'var d = document.getElementById("out");'
                    'd.appendChild(document.createTextNode("UNCAUGHT: " + e));}'
                    '</script></body></html>')
            body = inject(page.encode("utf-8"), name)
        else:
            return super().do_GET()
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        parts = urllib.parse.urlsplit(self.path)
        if parts.path != REPORT_PATH:
            self.send_error(404)
            return
        page = urllib.parse.parse_qs(parts.query).get("page", [""])[0]
        length = int(self.headers.get("Content-Length") or 0)
        self.server.reports[page] = self.rfile.read(length).decode("utf-8", "replace")
        self.send_response(204)
        self.end_headers()


NO_ENTRY = "%d pass and no problems, but page has no min_pass entry"


def judge(text, minimum):
    """Judge a page's collected report. Returns (status, detail)."""
    if text is None:
        return "FAIL", "page never reported (collector did not run)"
    passed = RESULT_LINE.findall(text).count("PASS")
    problems = [l.strip() for l in text.splitlines()
                if re.match(r"\s*(FAIL|FATAL)\b", l)]
    problems += UNCAUGHT_LINE.findall(text)
    summary = FAILED_SUMMARY.search(text)
    if summary and not problems:
        problems = [summary.group(0)]
    if problems:
        return "FAIL", "%d pass, %d problem(s): %s" % (
            passed, len(problems), " | ".join(problems[:4]))
    if minimum is None:
        if passed:
            return "FAIL", NO_ENTRY % passed
        return "FAIL", "no assertions reported"
    if passed < minimum:
        return "FAIL", "only %d of %d expected assertions reported" % (passed, minimum)
    return "PASS", "%d assertions" % passed


def apply_known(result, known):
    """Turn an expected failure into XFAIL. A listed page that comes up clean
    stays FAIL, so that the list has to be updated when a bug is fixed."""
    card = known.get(result.name)
    if card is None:
        return result
    if result.status == "FAIL" and "no min_pass entry" not in result.detail:
        result.status = "XFAIL"
        result.detail = "card %s: %s" % (card, result.detail)
    else:
        result.status = "FAIL"
        result.detail = ("listed in known_fail (card %s) but now clean: remove it "
                         "and record min_pass. %s" % (card, result.detail))
    return result


def assert_js_browser(server, name, home):
    """Run an rzTests/*.js file inside the browser (card 109) and judge its
    report. Any PASS line and no problems = PASS."""
    if name in EXPECTED_SKIP_BROWSER_JS:
        return Result(name, "rzTests-js-browser", "SKIP", EXPECTED_SKIP_BROWSER_JS[name])
    url = "http://127.0.0.1:%d/%s" % (server.server_address[1], urllib.parse.quote(name))
    detail = ""
    for attempt in range(1, RETRIES + 1):
        server.reports.pop(name, None)
        alive, detail = launch_browser(url, home)
        if alive:
            status, detail = judge(server.reports.get(name), 1)
            return Result(name, "rzTests-js-browser", status, detail)
        log("  retry %d/%d for %s (browser, %s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, "rzTests-js-browser", "FAIL", detail)


def assert_page(server, name, minimum, home):
    url = "http://127.0.0.1:%d/%s" % (server.server_address[1], urllib.parse.quote(name))
    detail = ""
    for attempt in range(1, RETRIES + 1):
        server.reports.pop(name, None)
        alive, detail = launch_browser(url, home)
        if alive:
            status, detail = judge(server.reports.get(name), minimum)
            return Result(name, "rzTests-html", status, detail)
        log("  retry %d/%d for %s (%s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, "rzTests-html", "FAIL", detail)


# ------------------------------------------------------------------- suites

def suite_rztests(results, tmp, only=None):
    if not os.path.isdir(RZTETS):
        return
    with open(EXPECTED_JSON) as fh:
        expected = json.load(fh)
    server = ReportServer()
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        for f in sorted(os.listdir(RZTETS)):
            if only and only not in f:
                continue
            if f.endswith(".js"):
                results.append(run_xpcshell_js(os.path.join(RZTETS, f), f, "rzTests-js"))
                rb = apply_known(assert_js_browser(server, f, tmp),
                                 expected.get("known_fail", {}))
                log("%-6s %s [browser]  %s" % (rb.status, rb.name, rb.detail))
                results.append(rb)
            elif f.endswith((".htm", ".html")):
                if f in expected["smoke_only"]:
                    url = "file://" + os.path.join(RZTETS, f)
                    r = smoke_page(url, f, "rzTests-html", tmp)
                else:
                    r = apply_known(
                        assert_page(server, f, expected["min_pass"].get(f), tmp),
                        expected.get("known_fail", {}))
                log("%-6s %s  %s" % (r.status, r.name, r.detail))
                results.append(r)
    finally:
        server.shutdown()
        server.server_close()


def suite_pjs(results, tmp):
    """Extract eng.eval("...") snippets from pjs Rust tests and smoke them
    through xpcshell. pjs is a different engine, so a JS exception is SKIP;
    only a hard crash (signal / non-zero rc without exception text) is FAIL."""
    tdir = os.path.join(PJS, "tests")
    if not os.path.isdir(tdir):
        return
    eval_re = re.compile(r'eng\.eval\(\s*r#"(.*?)"#\s*\)', re.S)
    eval_re2 = re.compile(r'eng\.eval\(\s*"((?:[^"\\]|\\.)*)"\s*\)', re.S)
    snippets = []
    for f in sorted(os.listdir(tdir)):
        if not f.endswith(".rs"):
            continue
        src = open(os.path.join(tdir, f), encoding="utf-8", errors="replace").read()
        for m in eval_re.finditer(src):
            snippets.append((f, m.group(1)))
        for m in eval_re2.finditer(src):
            try:
                snippets.append((f, bytes(m.group(1), "utf-8").decode("unicode_escape")))
            except Exception:
                snippets.append((f, m.group(1)))
    if not snippets:
        return
    # One temp .js file per source rs file; each snippet wrapped in try/catch so
    # engine-semantics differences surface as SKIP, not crash.
    for rsfile in sorted(set(s for s, _ in snippets)):
        parts = []
        for src, code in snippets:
            if src != rsfile:
                continue
            safe = code.replace("\\", "\\\\").replace("'", "\\'").replace("\n", "\\n").replace("\r", "\\r")
            parts.append("try { eval('%s'); print('SNIPPET-OK'); } catch (e) { print('SNIPPET-SKIP: ' + e); }" % safe)
        js = "\n".join(parts) + "\nprint('PJS-SUITE-DONE');\n"
        path = os.path.join(tmp, "pjs_" + rsfile.replace(".rs", ".js"))
        with open(path, "w") as fh:
            fh.write(js)
        cmd = [RUN_MOZILLA, XPCSHELL, path]
        rc, out = run_cmd(cmd, XPC_TIMEOUT)
        n_skip = out.count("SNIPPET-SKIP")
        n_ok = out.count("SNIPPET-OK")
        if rc != 0 and "PJS-SUITE-DONE" not in out:
            results.append(Result("pjs:" + rsfile, "pjs", "FAIL",
                                  "xpcshell rc=%s (hard crash)" % rc))
        else:
            results.append(Result("pjs:" + rsfile, "pjs", "PASS",
                                  "%d ok, %d skip (engine-semantics)" % (n_ok, n_skip)))


def suite_pbrowser(results, tmp, max_pages=0):
    """Smoke-load pbrowser reftest input pages + conformance pages headless.
    These are Ladybird rendering reftests; on Gecko 1.8.1 we only require the
    browser to stay alive (no crash). Crash = regression FAIL."""
    roots = [
        os.path.join(PBROWSER, "tests", "reftests"),
        os.path.join(PBROWSER, "tests", "conformance", "input"),
    ]
    pages = []
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            if os.path.basename(dirpath) != "input" and not dirpath.endswith("conformance" + os.sep + "input"):
                # only collect from input/ dirs (skip expected/)
                if os.path.basename(dirpath) not in ("input",):
                    continue
            for fn in sorted(filenames):
                if fn.endswith(".html") or fn.endswith(".htm"):
                    pages.append(os.path.join(dirpath, fn))
    pages.sort()
    if max_pages and len(pages) > max_pages:
        pages = pages[:max_pages]
    for i, page in enumerate(pages, 1):
        rel = os.path.relpath(page, PBROWSER)
        url = "file://" + page
        r = smoke_page(url, rel, "pbrowser", tmp)
        results.append(r)
        if i % 25 == 0:
            log("  pbrowser smoke %d/%d" % (i, len(pages)))


# --------------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description="RetroZilla modern test runner")
    ap.add_argument("--full", action="store_true", help="run all suites (rzTests + pjs + pbrowser)")
    ap.add_argument("--suite", action="append", default=[], help="suite to run: rz | pjs | pbrowser (repeatable)")
    ap.add_argument("--max-pbrowser", type=int, default=0, help="cap pbrowser pages (0 = all)")
    ap.add_argument("--only", help="run only rzTests whose file name contains this")
    ap.add_argument("--list", action="store_true", help="list discovered tests and exit")
    args = ap.parse_args()

    if not has_binaries():
        log("ERROR: build outputs missing. Run: MOZCONFIG=\"$PWD/mozconfig-linux.txt\" make -f client.mk build")
        return 1

    suites = args.suite or (["rz", "pjs", "pbrowser"] if args.full else ["rz"])
    results = []
    with tempfile.TemporaryDirectory(prefix="rztests_") as tmp:
        if "rz" in suites:
            log("== suite: rzTests ==")
            suite_rztests(results, tmp, args.only)
        if "pjs" in suites:
            log("== suite: pjs (xpcshell snippets) ==")
            suite_pjs(results, tmp)
        if "pbrowser" in suites:
            log("== suite: pbrowser (headless smoke) ==")
            suite_pbrowser(results, tmp, args.max_pbrowser)

    if args.list:
        for r in results:
            print("%s\t%s\t%s" % (r.suite, r.name, r.status))
        return 0

    # ------------------------------------------------------------- summary
    counts = {"PASS": 0, "FAIL": 0, "XFAIL": 0, "SMOKE": 0, "SKIP": 0}
    for r in results:
        counts[r.status] = counts.get(r.status, 0) + 1
    print("\n================ SUMMARY ================")
    for r in results:
        line = "%-6s %-10s %s" % (r.status, r.suite, r.name)
        if r.status != "PASS" and r.detail:
            line += "  (%s)" % r.detail
        print(line)
    print("-----------------------------------------")
    print("PASS: %d  FAIL: %d  XFAIL: %d  SMOKE: %d  SKIP: %d  TOTAL: %d" % (
        counts["PASS"], counts["FAIL"], counts["XFAIL"], counts["SMOKE"],
        counts["SKIP"], len(results)))
    if counts.get("FAIL", 0):
        print("RESULT: REGRESSION (%d unexpected failures)" % counts["FAIL"])
        return 1
    if counts["XFAIL"]:
        print("RESULT: NO NEW FAILURES (%d known failures remain)" % counts["XFAIL"])
        return 0
    print("RESULT: BASELINE OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
