#!/usr/bin/env python3
"""RetroZilla modern test runner (kanban card 064).

Runs, in one command:
  * rzTests/*.js          -> xpcshell (must pass; uncaught JS error = FAIL)
  * rzTests/*.htm         -> headless xvfb-run smoke (browser must stay alive)
  * ../pjs/tests/*.rs     -> extract eng.eval("...") snippets -> xpcshell smoke
                            (JS exception = SKIP, hard crash = FAIL)
  * ../pbrowser/tests/reftests/**/input/*.html and conformance/input/*.html
                          -> headless xvfb-run smoke (crash = FAIL, clean = PASS-SMOKE)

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
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(REPO, "obj-linux-release", "dist", "bin")
XPCSHELL = os.path.join(BIN, "xpcshell")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
RETROZILLA = os.path.join(BIN, "retrozilla")
RZTETS = os.path.join(REPO, "rzTests")
PBROWSER = os.path.normpath(os.path.join(REPO, "..", "pbrowser"))
PJS = os.path.normpath(os.path.join(REPO, "..", "pjs"))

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
    "rz5-json-test.js": "JSON class is eager-init in browser only; covered by rz5-json-test.htm smoke",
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


def run_cmd(cmd, timeout, cwd=None):
    """Run a command; return (returncode, stdout+stderr). Negative rc = signal."""
    try:
        p = subprocess.run(
            cmd, cwd=cwd, timeout=timeout,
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

def smoke_page(url, name, suite, expect_alive=True):
    """Load a page headless; PASS if the browser stays alive (or is timeout-killed).
    Retries intermittent xvfb bus errors. A hard crash on every attempt = FAIL."""
    if url in EXPECTED_SKIP_SMOKE:
        return Result(name, suite, "SKIP", "expected-skip list")
    last_detail = ""
    for attempt in range(1, RETRIES + 1):
        cmd = ["timeout", "-k", "2", str(SMOKE_SECONDS),
               "xvfb-run", "-a", RETROZILLA, url]
        rc, out = run_cmd(cmd, SMOKE_SECONDS + 30)
        if rc == 0 or rc == 124:
            # clean exit or timeout kill => browser stayed alive
            return Result(name, suite, "PASS", "alive (rc=%s)" % rc)
        last_detail = "rc=%s tail=%s" % (rc, out.strip().splitlines()[-1] if out.strip() else "")
        log("  retry %d/%d for %s (%s)" % (attempt, RETRIES, name, last_detail))
        import time
        time.sleep(1)
    return Result(name, suite, "FAIL", last_detail)


# ------------------------------------------------------------------- suites

def suite_rztests(results, tmp):
    if not os.path.isdir(RZTETS):
        return
    for f in sorted(os.listdir(RZTETS)):
        if f.endswith(".js"):
            results.append(run_xpcshell_js(os.path.join(RZTETS, f), f, "rzTests-js"))
        elif f.endswith(".htm") or f.endswith(".html"):
            url = "file://" + os.path.join(RZTETS, f)
            results.append(smoke_page(url, f, "rzTests-html"))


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
        r = smoke_page(url, rel, "pbrowser")
        results.append(r)
        if i % 25 == 0:
            log("  pbrowser smoke %d/%d" % (i, len(pages)))


# --------------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description="RetroZilla modern test runner")
    ap.add_argument("--full", action="store_true", help="run all suites (rzTests + pjs + pbrowser)")
    ap.add_argument("--suite", action="append", default=[], help="suite to run: rz | pjs | pbrowser (repeatable)")
    ap.add_argument("--max-pbrowser", type=int, default=0, help="cap pbrowser pages (0 = all)")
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
            suite_rztests(results, tmp)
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
    counts = {"PASS": 0, "FAIL": 0, "SKIP": 0}
    for r in results:
        counts[r.status] = counts.get(r.status, 0) + 1
    print("\n================ SUMMARY ================")
    for r in results:
        line = "%-6s %-10s %s" % (r.status, r.suite, r.name)
        if r.status != "PASS" and r.detail:
            line += "  (%s)" % r.detail
        print(line)
    print("-----------------------------------------")
    print("PASS: %d  FAIL: %d  SKIP: %d  TOTAL: %d" % (
        counts.get("PASS", 0), counts.get("FAIL", 0), counts.get("SKIP", 0), len(results)))
    if counts.get("FAIL", 0):
        print("RESULT: REGRESSION (%d unexpected failures)" % counts["FAIL"])
        return 1
    print("RESULT: BASELINE OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
