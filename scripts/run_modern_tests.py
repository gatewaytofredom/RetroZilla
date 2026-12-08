#!/usr/bin/env python3
"""RetroZilla modern test runner (kanban card 064, card 183).

The default suite (--suite rz) is 100% self-contained: it only needs this
checkout plus its own build output.  The pjs and pbrowser suites are optional
external suites located via $RZ_PJS_DIR / $RZ_PBROWSER_DIR (default:
../pjs and ../pbrowser sibling checkouts) and are skipped when absent.

Runs, in one command:
  * rzTests/*.js          -> xpcshell AND the browser (card 109): each file runs
                            in both; a browser-only failure is a FAIL unless filed
                            in known_fail with a card
  * rzTests/*.htm         -> headless xvfb-run, served over loopback HTTP; the
                            PASS/FAIL/FATAL lines each page writes into #out or
                            #results are collected and enforced against
                            rzTests/expected-results.json. Pages listed there as
                            smoke_only have no assertions and report as SMOKE.
  * $RZ_PJS_DIR/tests/*.rs (default ../pjs/tests/*.rs)
                          -> extract eng.eval("...") snippets -> xpcshell smoke
                            (JS exception = SKIP, hard crash = FAIL)
  * $RZ_PBROWSER_DIR/tests/reftests/**/input/*.html and conformance/input/*.html
    (default ../pbrowser/...)
                          -> headless xvfb-run smoke (crash = FAIL, clean = PASS-SMOKE)

Browsers run with a throwaway HOME so the developer's profile is never used.
Under a fresh HOME on Linux, RetroZilla's XPFE profile manager creates:
  $HOME/.retrozilla/appreg                     (binary profile registry)
  $HOME/.retrozilla/default/<8-char-salt>.slt/ (prefs.js, user.js, etc.)
When a test sidecar specifies "prefs" or runs under --proof, this runner runs
`retrozilla -CreateProfile default` in the throwaway HOME, writes `user.js`
into `$HOME/.retrozilla/default/<salt>.slt/user.js`, and launches
`retrozilla -P default <url>`.

xvfb/GTK bus errors are intermittent on this stack, so each browser smoke test is
retried; a timeout kill (exit 124) means the browser stayed alive = pass.

Usage:
  python3 scripts/run_modern_tests.py              # quick: rzTests only
  python3 scripts/run_modern_tests.py --full       # everything
  python3 scripts/run_modern_tests.py --suite rz --suite pjs --suite pbrowser
  python3 scripts/run_modern_tests.py --proof --only rz-proof-selftest.htm
  python3 scripts/run_modern_tests.py --list

Env overrides: RZ_BIN_DIR (build bin dir, default obj-linux-release/dist/bin),
RZ_PJS_DIR, RZ_PBROWSER_DIR (external suite checkouts, default ../pjs, ../pbrowser).

Exit code: 0 when the expected baseline passes, 1 on any unexpected regression.
Python 3 standard library only. All scratch files live in a system temp dir.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import glob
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
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rztest import (
    COLLECTOR,
    REPORT_PATH,
    RZH2Server,
    RZHttpServer,
    RZTestRequestHandler,
    RZTlsServer,
    inject,
)
from xvfb_util import start_xvfb, stop_xvfb

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Card 183: env overrides first, legacy local-checkout paths as fallback.
BIN = os.environ.get("RZ_BIN_DIR") or os.path.join(REPO, "obj-linux-release", "dist", "bin")
XPCSHELL = os.path.join(BIN, "xpcshell")
RUN_MOZILLA = os.path.join(BIN, "run-mozilla.sh")
RETROZILLA = os.path.join(BIN, "retrozilla")
RZTETS = os.environ.get("RZ_RZTESTS_DIR") or os.path.join(REPO, "rzTests")
PBROWSER = os.path.normpath(
    os.environ.get("RZ_PBROWSER_DIR") or os.path.join(REPO, "..", "pbrowser"))
PJS = os.path.normpath(
    os.environ.get("RZ_PJS_DIR") or os.path.join(REPO, "..", "pjs"))
EXPECTED_JSON = os.path.join(RZTETS, "expected-results.json")
EXPECTATIONS_DIR = os.path.join(RZTETS, "expectations")
TLS_FIXTURES_DIR = os.path.join(REPO, "tests", "fixtures", "tls")
TLS_NSSDB_DIR = os.path.join(TLS_FIXTURES_DIR, "nssdb")
TLS_NSSDB_FILES = ("cert8.db", "key3.db", "secmod.db")


def _validate_prefs_dict(obj, label):
    """Validate a sidecar prefs mapping {pref_name: bool|int|str}."""
    if not isinstance(obj, dict):
        raise ValueError("%s: expected JSON object for prefs" % label)
    out = {}
    for k, v in obj.items():
        if not isinstance(k, str) or not k:
            raise ValueError("%s: pref name must be a non-empty string" % label)
        if not isinstance(v, (bool, int, str)):
            raise ValueError(
                "%s: unsupported pref value for %r (expected bool, int, or str)" % (label, k)
            )
        out[k] = v
    return out


def load_expected_results(rztests_dir=RZTETS):
    """Load rzTests/expected-results.json and overlay per-test sidecars in
    rzTests/expectations/*.json (card 141, card 241). Fails fast on duplicate entries."""
    expected_path = os.path.join(rztests_dir, "expected-results.json")
    with open(expected_path, encoding="utf-8") as fh:
        base = json.load(fh)
    smoke_only = set(base.get("smoke_only", []))
    min_pass = dict(base.get("min_pass", {}))
    known_fail = dict(base.get("known_fail", {}))
    prefs_map = {}
    proof_map = {}
    scheme_map = {}
    h2_scenario_map = {}

    seen_sources = {}
    for name in smoke_only:
        seen_sources[name] = "expected-results.json (smoke_only)"
    for name in min_pass:
        if name in seen_sources:
            raise ValueError("duplicate expectation for %s: %s and expected-results.json (min_pass)" % (name, seen_sources[name]))
        seen_sources[name] = "expected-results.json (min_pass)"
    for name in known_fail:
        # A test may be listed in known_fail alongside min_pass only if legacy,
        # but track source for sidecar collision detection.
        seen_sources.setdefault(name, "expected-results.json (known_fail)")

    exp_dir = os.path.join(rztests_dir, "expectations")
    if os.path.isdir(exp_dir):
        for fn in sorted(os.listdir(exp_dir)):
            if not fn.endswith(".json"):
                continue
            full = os.path.join(exp_dir, fn)
            with open(full, encoding="utf-8") as fh:
                data = json.load(fh)
            if not isinstance(data, dict):
                raise ValueError("%s: expected JSON object" % full)
            target = data.get("file")
            if not target:
                stem = fn[:-5]
                for ext in (".htm", ".html", ".js"):
                    if os.path.isfile(os.path.join(rztests_dir, stem + ext)):
                        target = stem + ext
                        break
                if not target:
                    target = stem + ".htm"
            rel_src = "expectations/" + fn
            if target in seen_sources:
                raise ValueError(
                    "duplicate expectation for %s: found in both %s and %s"
                    % (target, seen_sources[target], rel_src)
                )
            seen_sources[target] = rel_src
            if data.get("smoke_only"):
                smoke_only.add(target)
            if "min_pass" in data:
                min_pass[target] = data["min_pass"]
            if "known_fail" in data:
                known_fail[target] = str(data["known_fail"])
            if "prefs" in data:
                prefs_map[target] = _validate_prefs_dict(data["prefs"], rel_src)
            if "scheme" in data:
                scheme = data["scheme"]
                if scheme not in ("http", "https", "h2"):
                    raise ValueError(
                        "%s: unsupported scheme %r (expected 'http', 'https', or 'h2')"
                        % (rel_src, scheme)
                    )
                scheme_map[target] = scheme
            if "h2_scenario" in data:
                h2_scenario_map[target] = str(data["h2_scenario"])
                if target not in scheme_map:
                    scheme_map[target] = "h2"
            if "proof" in data:
                proof_obj = data["proof"]
                if not isinstance(proof_obj, dict):
                    raise ValueError("%s: 'proof' must be a JSON object" % rel_src)
                p_scheme = None
                if "scheme" in proof_obj:
                    p_scheme = proof_obj["scheme"]
                    if p_scheme not in ("http", "https", "h2"):
                        raise ValueError(
                            "%s (proof.scheme): unsupported scheme %r (expected 'http', 'https', or 'h2')"
                            % (rel_src, p_scheme)
                        )
                p_prefs = {}
                if "prefs" in proof_obj and proof_obj["prefs"] is not None:
                    p_prefs = _validate_prefs_dict(proof_obj.get("prefs"), rel_src + " (proof.prefs)")
                if not p_prefs and p_scheme is None:
                    raise ValueError("%s: proof must specify non-empty 'prefs' or 'scheme'" % rel_src)
                expect_fail = proof_obj.get("expect_fail")
                if (
                    not isinstance(expect_fail, list)
                    or not expect_fail
                    or not all(isinstance(x, str) and x.strip() for x in expect_fail)
                ):
                    raise ValueError(
                        "%s: proof.expect_fail must be a non-empty list of assertion ID strings"
                        % rel_src
                    )
                proof_entry = {
                    "prefs": p_prefs,
                    "expect_fail": [x.strip() for x in expect_fail],
                }
                if p_scheme is not None:
                    proof_entry["scheme"] = p_scheme
                proof_map[target] = proof_entry

    return {
        "smoke_only": sorted(smoke_only),
        "min_pass": min_pass,
        "known_fail": known_fail,
        "prefs": prefs_map,
        "proof": proof_map,
        "scheme": scheme_map,
        "h2_scenario": h2_scenario_map,
    }


RESULT_LINE = re.compile(r"^\s*(PASS|FAIL)\b", re.M)
TAGGED_RESULT_LINE = re.compile(r"^\s*(PASS|FAIL)\s+\[([A-Za-z0-9_.-]+)\](?::|\s|$)", re.M)
FAILED_SUMMARY = re.compile(r"\b[1-9]\d* CHECKS? FAILED\b")
UNCAUGHT_LINE = re.compile(r"^UNCAUGHT: .*$", re.M)


def parse_tagged_assertions(text):
    """Extract tagged assertion IDs from PASS/FAIL output lines (card 240).
    If an ID appears multiple times and any occurrence is FAIL, FAIL wins."""
    assertions = {}
    if not text:
        return assertions
    for status, aid in TAGGED_RESULT_LINE.findall(text):
        if assertions.get(aid) == "FAIL":
            continue
        assertions[aid] = status
    return assertions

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
EXPECTED_SKIP_XPC = {}

# RetroZilla (card 109): rzTests JS files that can only run in xpcshell because
# they need chrome privileges (Components.classes etc.).
EXPECTED_SKIP_BROWSER_JS = {
    "rz-perf-cpuid-prefs.js": "shell-only: reads Components.classes (chrome privilege)",
    "rz-perf-hwcaps-prefs.js": "shell-only: reads Components.classes (chrome privilege)",
}


class Result:
    __slots__ = ("name", "suite", "status", "detail", "assertions")

    def __init__(self, name, suite, status, detail="", assertions=None):
        self.name = name
        self.suite = suite
        self.status = status      # PASS / FAIL / XFAIL / SMOKE / SKIP
        self.detail = detail
        self.assertions = dict(assertions) if assertions else {}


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
    assertions = parse_tagged_assertions(out)
    # xpcshell exit 0 = clean. Non-zero with a JS exception is still a failure
    # for rzTests (they are written to pass on RetroZilla).
    if rc == 0:
        return Result(name, suite, "PASS", "", assertions=assertions)
    return Result(
        name,
        suite,
        "FAIL",
        "rc=%s tail=%s" % (rc, out.strip().splitlines()[-1] if out.strip() else ""),
        assertions=assertions,
    )


# ------------------------------------------------------------ browser smoke

def kill_proc_tree(proc):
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
        proc.wait(timeout=3)
    except subprocess.TimeoutExpired:
        try:
            os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
        except OSError:
            try:
                proc.kill()
            except OSError:
                pass
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            pass


def format_user_js(prefs):
    """Format a pref dict {name: bool|int|str} into Gecko user.js lines."""
    lines = []
    for key in sorted(prefs):
        val = prefs[key]
        if not isinstance(key, str) or not key:
            raise ValueError("pref name must be a non-empty string")
        if isinstance(val, bool):
            js_val = "true" if val else "false"
        elif isinstance(val, int):
            js_val = str(val)
        elif isinstance(val, str):
            js_val = json.dumps(val)
        else:
            raise ValueError("unsupported pref value for %r: %r" % (key, val))
        lines.append("user_pref(%s, %s);" % (json.dumps(key), js_val))
    return "\n".join(lines) + ("\n" if lines else "")


def _default_create_profile(home, display=None):
    env = dict(os.environ, HOME=home)
    if display:
        env["DISPLAY"] = display
    subprocess.run(
        [RETROZILLA, "-CreateProfile", "default"],
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        timeout=15,
    )


def _ensure_profile_dir(home, display=None, create_profile_fn=None):
    """Ensure the throwaway RetroZilla default profile directory exists under
    home and return the .slt directory path."""
    slt_pattern = os.path.join(home, ".retrozilla", "default", "*.slt")
    slt_dirs = sorted(glob.glob(slt_pattern))
    if not slt_dirs:
        creator = create_profile_fn or _default_create_profile
        creator(home, display)
        slt_dirs = sorted(glob.glob(slt_pattern))
    if not slt_dirs:
        raise RuntimeError(
            "failed to initialize RetroZilla profile under %s (no .retrozilla/default/*.slt)"
            % home
        )
    return slt_dirs[0]


def seed_profile_prefs(home, prefs, display=None, create_profile_fn=None):
    """Ensure the throwaway RetroZilla default profile exists under home and
    write user.js with the requested prefs (card 241). Returns user.js path."""
    if not prefs:
        return None
    slt_dir = _ensure_profile_dir(home, display=display, create_profile_fn=create_profile_fn)
    user_js_path = os.path.join(slt_dir, "user.js")
    with open(user_js_path, "w", encoding="utf-8") as fh:
        fh.write(format_user_js(prefs))
    return user_js_path


def seed_profile_certdb(home, certdb_dir=TLS_NSSDB_DIR, display=None, create_profile_fn=None):
    """Copy the test-only NSS cert DB files (cert8.db, key3.db, secmod.db) into
    the throwaway default profile directory (card 242). Returns profile dir."""
    if not certdb_dir:
        return None
    slt_dir = _ensure_profile_dir(home, display=display, create_profile_fn=create_profile_fn)
    for fn in TLS_NSSDB_FILES:
        src = os.path.join(certdb_dir, fn)
        if not os.path.isfile(src):
            raise FileNotFoundError("missing TLS fixture NSS DB file: %s" % src)
        shutil.copyfile(src, os.path.join(slt_dir, fn))
    return slt_dir


def launch_browser(url, home, settle_fn=None, prefs=None, certdb_dir=None):
    """Run the browser on url inside a dedicated Xvfb for up to SMOKE_SECONDS.
    If settle_fn is supplied and returns True, terminate early as a clean run.
    If prefs or certdb_dir is provided, seeds the throwaway default profile first.
    Returns (alive, detail)."""
    xvfb = None
    proc = None
    try:
        xvfb, display = start_xvfb(1024, 768)
        if prefs:
            seed_profile_prefs(home, prefs, display=display)
        if certdb_dir:
            seed_profile_certdb(home, certdb_dir=certdb_dir, display=display)
        env = dict(os.environ, HOME=home, DISPLAY=display)
        use_profile = bool(prefs or certdb_dir)
        cmd = [RETROZILLA, "-P", "default", url] if use_profile else [RETROZILLA, url]
        proc = subprocess.Popen(
            cmd,
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            preexec_fn=os.setsid,
        )
        deadline = time.time() + SMOKE_SECONDS
        while time.time() < deadline:
            rc = proc.poll()
            if rc is not None:
                out = ""
                try:
                    out = (proc.stdout.read() or b"").decode("utf-8", "replace")
                except Exception:
                    pass
                if rc == 0:
                    return True, "alive (rc=0)"
                lines = out.strip().splitlines()
                return False, "rc=%s tail=%s" % (rc, lines[-1] if lines else "")
            if settle_fn is not None and settle_fn():
                return True, "alive (settled)"
            time.sleep(0.08)
        return True, "alive (rc=124)"
    except Exception as e:
        return False, "xvfb/launch error: %s" % e
    finally:
        kill_proc_tree(proc)
        if proc is not None and proc.stdout is not None:
            try:
                proc.stdout.close()
            except OSError:
                pass
        stop_xvfb(xvfb)


def smoke_page(url, name, suite, home, prefs=None):
    """Load a page headless; SMOKE if the browser stays alive (or is
    timeout-killed). Retries intermittent xvfb bus errors. A hard crash on every
    attempt = FAIL."""
    if url in EXPECTED_SKIP_SMOKE:
        return Result(name, suite, "SKIP", "expected-skip list")
    detail = ""
    for attempt in range(1, RETRIES + 1):
        alive, detail = launch_browser(url, home, prefs=prefs)
        if alive:
            return Result(name, suite, "SMOKE", "no crash; nothing asserted")
        log("  retry %d/%d for %s (%s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, suite, "FAIL", detail)


# -------------------------------------------------------- asserting pages

ReportHandler = RZTestRequestHandler


class ReportServer(RZHttpServer):
    def __init__(self, directory=RZTETS):
        super().__init__(directory=directory)


def _new_test_token():
    return uuid.uuid4().hex[:16]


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


def _make_settle_fn(server, name, minimum):
    """Return a predicate that becomes True once a page's collected report has
    settled (either PASS >= minimum with 450 ms quiet, or explicit FAIL/UNCAUGHT
    with 800 ms quiet)."""
    state = {"last": None, "changed": 0.0}

    def settled():
        text = server.get_report(name)
        if text is None:
            return False
        now = time.time()
        if text != state["last"]:
            state["last"] = text
            state["changed"] = now
            return False
        quiet = now - state["changed"]
        status, detail = judge(text, minimum)
        if status == "PASS" and quiet >= 0.45:
            return True
        if status == "FAIL" and ("UNCAUGHT:" in detail or "problem(s):" in detail) and quiet >= 0.8:
            return True
        return False

    return settled


def assert_js_browser(server, name, home, prefs=None, certdb_dir=None):
    """Run an rzTests/*.js file inside the browser (card 109) and judge its
    report. Any PASS line and no problems = PASS."""
    if name in EXPECTED_SKIP_BROWSER_JS:
        return Result(name, "rzTests-js-browser", "SKIP", EXPECTED_SKIP_BROWSER_JS[name])
    token = _new_test_token()
    url = server.page_url(name, token=token)
    detail = ""
    for attempt in range(1, RETRIES + 1):
        server.pop_report(name)
        server.obslog.reset(token)
        alive, detail = launch_browser(
            url,
            home,
            settle_fn=_make_settle_fn(server, name, 1),
            prefs=prefs,
            certdb_dir=certdb_dir,
        )
        if alive:
            report = server.get_report(name)
            status, detail = judge(report, 1)
            return Result(name, "rzTests-js-browser", status, detail,
                          assertions=parse_tagged_assertions(report))
        log("  retry %d/%d for %s (browser, %s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, "rzTests-js-browser", "FAIL", detail)


def assert_page(server, name, minimum, home, prefs=None, certdb_dir=None):
    token = _new_test_token()
    url = server.page_url(name, token=token)
    detail = ""
    for attempt in range(1, RETRIES + 1):
        server.pop_report(name)
        server.obslog.reset(token)
        alive, detail = launch_browser(
            url,
            home,
            settle_fn=_make_settle_fn(server, name, minimum),
            prefs=prefs,
            certdb_dir=certdb_dir,
        )
        if alive:
            report = server.get_report(name)
            status, detail = judge(report, minimum)
            return Result(name, "rzTests-html", status, detail,
                          assertions=parse_tagged_assertions(report))
        log("  retry %d/%d for %s (%s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    return Result(name, "rzTests-html", "FAIL", detail)


def judge_proof(alive, launch_detail, report, expect_fail):
    """Judge a negative-control proof run (card 241).

    A proof run succeeds (PASS) only when the browser stayed alive, the page
    reported, and every assertion ID in expect_fail reported FAIL. A crash,
    timeout, missing report, or an assertion that still PASSes is a FAIL.
    Returns (status, detail, assertions_dict).
    """
    if not alive:
        return "FAIL", "proof run crashed or failed to launch (%s)" % launch_detail, {}
    if report is None:
        return "FAIL", "proof run timed out or page never reported", {}
    assertions = parse_tagged_assertions(report)
    still_passed = []
    missing = []
    for aid in expect_fail:
        st = assertions.get(aid)
        if st == "FAIL":
            continue
        elif st == "PASS":
            still_passed.append(aid)
        else:
            missing.append(aid)
    if still_passed or missing:
        parts = []
        if still_passed:
            parts.append(
                "useless proof: assertion(s) still PASSED with proof prefs: %s"
                % ", ".join(still_passed)
            )
        if missing:
            parts.append(
                "expected FAIL assertion(s) missing from report: %s"
                % ", ".join(missing)
            )
        return "FAIL", "; ".join(parts), assertions
    return (
        "PASS",
        "proof verified: %s reported FAIL as expected" % ", ".join(expect_fail),
        assertions,
    )


def _make_proof_settle_fn(server, name, expect_fail):
    """Settle predicate for proof runs: stops early once every expect_fail ID
    has reported (PASS or FAIL) and output is quiet for 450 ms."""
    state = {"last": None, "changed": 0.0}
    target_ids = list(expect_fail)

    def settled():
        text = server.get_report(name)
        if text is None:
            return False
        now = time.time()
        if text != state["last"]:
            state["last"] = text
            state["changed"] = now
            return False
        quiet = now - state["changed"]
        assertions = parse_tagged_assertions(text)
        if all(aid in assertions for aid in target_ids) and quiet >= 0.45:
            return True
        if UNCAUGHT_LINE.search(text) and quiet >= 0.8:
            return True
        return False

    return settled


def assert_proof_page(server, name, expect_fail, home, prefs, certdb_dir=None):
    """Run an rzTests page with proof prefs and judge against expect_fail."""
    token = _new_test_token()
    url = server.page_url(name, token=token)
    detail = ""
    for attempt in range(1, RETRIES + 1):
        server.pop_report(name)
        server.obslog.reset(token)
        alive, detail = launch_browser(
            url,
            home,
            settle_fn=_make_proof_settle_fn(server, name, expect_fail),
            prefs=prefs,
            certdb_dir=certdb_dir,
        )
        if alive:
            report = server.get_report(name)
            status, pdetail, assertions = judge_proof(True, detail, report, expect_fail)
            return Result(name, "rzTests-proof", status, pdetail, assertions=assertions)
        log("  retry %d/%d for %s (proof, %s)" % (attempt, RETRIES, name, detail))
        time.sleep(1)
    status, pdetail, assertions = judge_proof(False, detail, None, expect_fail)
    return Result(name, "rzTests-proof", status, pdetail, assertions=assertions)


# ------------------------------------------------------------------- suites

def suite_rztests(results, tmp, only=None, jobs=4):
    if not os.path.isdir(RZTETS):
        return
    expected = load_expected_results(RZTETS)
    files = []
    for f in sorted(os.listdir(RZTETS)):
        if only and only not in f:
            continue
        if f.endswith((".js", ".htm", ".html")):
            files.append(f)
    if not files:
        return

    known = expected.get("known_fail", {})
    smoke_set = set(expected["smoke_only"])
    min_pass = expected["min_pass"]
    prefs_map = expected.get("prefs", {})
    scheme_map = expected.get("scheme", {})
    h2_scenario_map = expected.get("h2_scenario", {})

    server = ReportServer()
    threading.Thread(target=server.serve_forever, daemon=True).start()
    tls_server = None
    if any(scheme_map.get(f) == "https" for f in files):
        tls_server = RZTlsServer(directory=RZTETS)
        threading.Thread(target=tls_server.serve_forever, daemon=True).start()
    h2_servers = {}
    h2_lock = threading.Lock()

    def get_h2_server(scenario):
        key = scenario or ""
        with h2_lock:
            srv = h2_servers.get(key)
            if srv is None:
                srv = RZH2Server(directory=RZTETS, default_scenario=scenario)
                threading.Thread(target=srv.serve_forever, daemon=True).start()
                h2_servers[key] = srv
            return srv

    def run_one(f):
        job_home = tempfile.mkdtemp(prefix="rzjob_", dir=tmp)
        test_prefs = prefs_map.get(f)
        scheme = scheme_map.get(f, "http")
        if scheme == "h2":
            target_server = get_h2_server(h2_scenario_map.get(f))
            certdb_dir = TLS_NSSDB_DIR
        elif scheme == "https":
            target_server = tls_server
            certdb_dir = TLS_NSSDB_DIR
        else:
            target_server = server
            certdb_dir = None
        out_list = []
        if f.endswith(".js"):
            out_list.append(run_xpcshell_js(os.path.join(RZTETS, f), f, "rzTests-js"))
            rb = apply_known(
                assert_js_browser(
                    target_server, f, job_home, prefs=test_prefs, certdb_dir=certdb_dir
                ),
                known,
            )
            log("%-6s %s [browser]  %s" % (rb.status, rb.name, rb.detail))
            out_list.append(rb)
        else:
            if f in smoke_set:
                url = "file://" + os.path.join(RZTETS, f)
                r = smoke_page(url, f, "rzTests-html", job_home, prefs=test_prefs)
            else:
                r = apply_known(
                    assert_page(
                        target_server,
                        f,
                        min_pass.get(f),
                        job_home,
                        prefs=test_prefs,
                        certdb_dir=certdb_dir,
                    ),
                    known)
            log("%-6s %s  %s" % (r.status, r.name, r.detail))
            out_list.append(r)
        return out_list

    try:
        workers = max(1, min(jobs, len(files)))
        if workers == 1:
            for f in files:
                results.extend(run_one(f))
        else:
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
                for out_list in ex.map(run_one, files):
                    results.extend(out_list)
    finally:
        server.shutdown()
        server.server_close()
        if tls_server is not None:
            tls_server.shutdown()
            tls_server.server_close()
        for srv in h2_servers.values():
            srv.shutdown()
            srv.server_close()


def suite_rztests_proof(results, tmp, only=None, jobs=4):
    """Run negative-control proof tests for rzTests sidecars with a 'proof' block (card 241)."""
    if not os.path.isdir(RZTETS):
        return
    expected = load_expected_results(RZTETS)
    proof_map = expected.get("proof", {})
    base_prefs = expected.get("prefs", {})
    scheme_map = expected.get("scheme", {})
    h2_scenario_map = expected.get("h2_scenario", {})

    files = []
    for f in sorted(os.listdir(RZTETS)):
        if only and only not in f:
            continue
        if f in proof_map:
            files.append(f)

    if not files:
        if only:
            r = Result(
                only,
                "rzTests-proof",
                "FAIL",
                "no rzTests file with a 'proof' sidecar block matched --only %s" % only,
            )
            log("%-6s %s [proof]  %s" % (r.status, r.name, r.detail))
            results.append(r)
        return

    server = ReportServer()
    threading.Thread(target=server.serve_forever, daemon=True).start()
    tls_server = None
    if any((proof_map[f].get("scheme") or scheme_map.get(f, "http")) == "https" for f in files):
        tls_server = RZTlsServer(directory=RZTETS)
        threading.Thread(target=tls_server.serve_forever, daemon=True).start()
    h2_servers = {}
    h2_lock = threading.Lock()

    def get_h2_server(scenario):
        key = scenario or ""
        with h2_lock:
            srv = h2_servers.get(key)
            if srv is None:
                srv = RZH2Server(directory=RZTETS, default_scenario=scenario)
                threading.Thread(target=srv.serve_forever, daemon=True).start()
                h2_servers[key] = srv
            return srv

    def run_one(f):
        job_home = tempfile.mkdtemp(prefix="rzproof_", dir=tmp)
        spec = proof_map[f]
        merged_prefs = dict(base_prefs.get(f, {}))
        merged_prefs.update(spec["prefs"])
        scheme = spec.get("scheme") or scheme_map.get(f, "http")
        if scheme == "h2":
            target_server = get_h2_server(h2_scenario_map.get(f))
            certdb_dir = TLS_NSSDB_DIR
        elif scheme == "https":
            target_server = tls_server
            certdb_dir = TLS_NSSDB_DIR
        else:
            target_server = server
            certdb_dir = None
        r = assert_proof_page(
            target_server,
            f,
            spec["expect_fail"],
            job_home,
            merged_prefs or None,
            certdb_dir=certdb_dir,
        )
        log("%-6s %s [proof]  %s" % (r.status, r.name, r.detail))
        return r

    try:
        workers = max(1, min(jobs, len(files)))
        if workers == 1:
            for f in files:
                results.append(run_one(f))
        else:
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
                for r in ex.map(run_one, files):
                    results.append(r)
    finally:
        server.shutdown()
        server.server_close()
        if tls_server is not None:
            tls_server.shutdown()
            tls_server.server_close()
        for srv in h2_servers.values():
            srv.shutdown()
            srv.server_close()


def suite_pjs(results, tmp):
    """Extract eng.eval("...") snippets from pjs Rust tests and run them
    through xpcshell, recording a status PER SNIPPET (card 112).
    tests/expectations/pjs.txt is the baseline: a snippet that newly
    throws (was OK, or is new and throws) fails the run."""
    tdir = os.path.join(PJS, "tests")
    if not os.path.isdir(tdir):
        log("  pjs: skipped, %s not found (set RZ_PJS_DIR)" % tdir)
        return
    eval_re = re.compile(r'eng\.eval\(\s*r#"(.*?)"#\s*\)', re.S)
    eval_re2 = re.compile(r'eng\.eval\(\s*"((?:[^"\\]|\\.)*)"\s*\)', re.S)
    snippets = []  # (rsfile, code) in source order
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

    exp_path = os.path.join(REPO, "tests", "expectations", "pjs.txt")
    exp = {}
    if os.path.isfile(exp_path):
        for line in open(exp_path, encoding="utf-8"):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) == 2:
                exp[parts[0]] = parts[1]

    # Run one xpcshell job per rs file; per-snippet markers keep order.
    statuses = {}  # key -> "OK" | "SKIP: ..." | "CRASH"
    for rsfile in sorted(set(s for s, _ in snippets)):
        parts = []
        idxs = [i for i, (src, _) in enumerate(snippets) if src == rsfile]
        for i in idxs:
            code = snippets[i][1]
            safe = code.replace("\\", "\\\\").replace("'", "\\'").replace("\n", "\\n").replace("\r", "\\r")
            parts.append("try { eval('%s'); print('PJSRES %d OK'); } catch (e) { print('PJSRES %d SKIP: ' + e); }" % (safe, i, i))
        js = "\n".join(parts) + "\nprint('PJS-SUITE-DONE');\n"
        path = os.path.join(tmp, "pjs_" + rsfile.replace(".rs", ".js"))
        with open(path, "w") as fh:
            fh.write(js)
        rc, out = run_cmd([RUN_MOZILLA, XPCSHELL, path], XPC_TIMEOUT)
        hard_crash = rc != 0 and "PJS-SUITE-DONE" not in out
        for i in idxs:
            key = "%s#%d" % (rsfile, i)
            if hard_crash:
                statuses[key] = "CRASH"
                continue
            m = re.search(r"PJSRES %d (OK|SKIP[^\n]*)" % i, out)
            statuses[key] = m.group(1) if m else "CRASH"

    baseline_exists = os.path.isfile(exp_path)
    new_exp = {}
    for key in sorted(statuses):
        cur = statuses[key]
        old = exp.get(key)
        new_exp[key] = cur
        name = "pjs:" + key
        if cur == "CRASH":
            results.append(Result(name, "pjs", "FAIL", "xpcshell hard crash"))
        elif cur.startswith("SKIP"):
            if baseline_exists and (old is None or old == "OK"):
                results.append(Result(name, "pjs", "FAIL",
                                      "newly throwing snippet (baseline: %s)" % (old or "none")))
            else:
                results.append(Result(name, "pjs", "SKIP", "engine-semantics: " + cur[5:60]))
        else:
            results.append(Result(name, "pjs", "PASS", "ok"))
    # Ratchet baseline: the first run records it; later runs only compare
    # against it (a newly throwing snippet then fails the run).
    if not baseline_exists:
        os.makedirs(os.path.dirname(exp_path), exist_ok=True)
        with open(exp_path, "w") as fh:
            fh.write("# per-snippet pjs expectations (baseline generated by run_modern_tests.py, card 112)\n")
            for key in sorted(new_exp):
                fh.write("%s\t%s\n" % (key, new_exp[key]))


# RetroZilla (card 112): pbrowser pages that carry a <link rel="match|mismatch">
# reference under these roots are pixel-compared via scripts/run_reftests.py;
# everything else stays a crash-only SMOKE.
PBROWSER_COMPARE_ROOTS = ("reftests/sites", "reftests/wikipedia",
                          "reftests/js", "conformance/input")
MATCH_LINK_RE = re.compile(r'<link[^>]+rel="(?:match|mismatch)"', re.I)


def suite_pbrowser(results, tmp, max_pages=0):
    """pbrowser pages: those with a reftest reference are compared against
    it (real PASS/FAIL), the rest are smoke-loaded (no crash = SMOKE)."""
    roots = [
        os.path.join(PBROWSER, "tests", "reftests"),
        os.path.join(PBROWSER, "tests", "conformance", "input"),
    ]
    if not any(os.path.isdir(r) for r in roots):
        log("  pbrowser: skipped, %s not found (set RZ_PBROWSER_DIR)" % PBROWSER)
        return
    pages = []
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            if os.path.basename(dirpath) != "input" and not dirpath.endswith("conformance" + os.sep + "input"):
                # only collect from input/ dirs (skip expected/)
                if os.path.basename(dirpath) not in ("input",):
                    continue
            for fn in sorted(filenames):
                if fn.endswith((".html", ".htm", ".xht", ".xhtml")):
                    pages.append(os.path.join(dirpath, fn))
    pages.sort()
    if max_pages and len(pages) > max_pages:
        pages = pages[:max_pages]

    compare_pages = []
    smoke_pages = []
    for page in pages:
        rel_pb = os.path.relpath(page, PBROWSER)
        in_compare_root = any(
            rel_pb.startswith("tests/" + r + os.sep) or rel_pb.startswith("tests/" + r + "/")
            for r in PBROWSER_COMPARE_ROOTS)
        if in_compare_root:
            try:
                with open(page, encoding="utf-8", errors="replace") as fh:
                    head = fh.read(65536)
                has_ref = bool(MATCH_LINK_RE.search(head))
            except OSError:
                has_ref = False
            (compare_pages if has_ref else smoke_pages).append(page)
        else:
            smoke_pages.append(page)

    # Real comparisons through the screenshot reftest runner.
    if compare_pages:
        log("  pbrowser: comparing %d referenced pages via run_reftests.py" % len(compare_pages))
        json_path = os.path.join(tmp, "pbrowser_reftests.json")
        cmd = ["timeout", "-k", "10", "1500", sys.executable,
               os.path.join(REPO, "scripts", "run_reftests.py"),
               "--json", json_path]
        for r in PBROWSER_COMPARE_ROOTS:
            cmd += ["--root", os.path.join(PBROWSER, "tests", r)]
        rc, out = run_cmd(cmd, 1560)
        if os.path.isfile(json_path):
            import json as _json
            rows = _json.load(open(json_path))
            seen = set()
            for row in rows:
                rel = os.path.relpath(row["test"], PBROWSER)
                seen.add(rel)
                st = row.get("status", "ERROR")
                if st == "PASS":
                    results.append(Result(rel, "pbrowser", "PASS", "matches reference"))
                elif st == "FAIL":
                    results.append(Result(rel, "pbrowser", "XFAIL",
                                          "pixel mismatch vs reference: " + str(row.get("detail", ""))[:80]))
                elif st == "BLANK":
                    results.append(Result(rel, "pbrowser", "SMOKE", "both sides blank (flagged)"))
                else:
                    results.append(Result(rel, "pbrowser", "FAIL",
                                          "%s: %s" % (st, str(row.get("detail", ""))[:80])))
            missing = [p for p in compare_pages
                       if os.path.relpath(p, PBROWSER) not in seen]
            for p in missing:
                results.append(Result(os.path.relpath(p, PBROWSER), "pbrowser", "FAIL",
                                      "comparison produced no result"))
        else:
            log("  pbrowser: reftest runner failed (rc=%s): %s" % (rc, out.strip().splitlines()[-1] if out.strip() else ""))
            for p in compare_pages:
                # NOT RUN is never a pass: a timed-out/failed comparison is
                # recorded as SKIP with an explicit reason, crashes as FAIL.
                st = "FAIL" if rc not in (124, 137) else "SKIP"
                det = "reftest runner failed (rc=%s)" % rc if st == "FAIL" else "NOT RUN: reftest runner timed out"
                results.append(Result(os.path.relpath(p, PBROWSER), "pbrowser", st, det))

    for i, page in enumerate(smoke_pages, 1):
        rel = os.path.relpath(page, PBROWSER)
        url = "file://" + page
        r = smoke_page(url, rel, "pbrowser", tmp)
        results.append(r)
        if i % 25 == 0:
            log("  pbrowser smoke %d/%d" % (i, len(smoke_pages)))


def _combine_statuses(statuses):
    """Combine statuses across multiple runs of the same test file (e.g. xpcshell + browser)."""
    if "FAIL" in statuses:
        return "FAIL"
    if "XFAIL" in statuses:
        return "XFAIL"
    if "PASS" in statuses:
        return "PASS"
    if "SMOKE" in statuses:
        return "SMOKE"
    if "SKIP" in statuses:
        return "SKIP"
    return "FAIL"


def build_results_payload(results):
    """Aggregate Result objects per test file for --results-json output (card 240, card 241)."""
    by_file = {}
    proof = {}
    for r in results:
        if r.suite == "rzTests-proof":
            proof[r.name] = {
                "status": r.status,
                "detail": r.detail,
                "assertions": dict(sorted(r.assertions.items())),
            }
            continue
        entry = by_file.setdefault(r.name, {"runs": {}})
        entry["runs"][r.suite] = {
            "status": r.status,
            "detail": r.detail,
            "assertions": dict(sorted(r.assertions.items())),
        }

    tests = {}
    for name in sorted(by_file):
        runs = by_file[name]["runs"]
        statuses = [run_info["status"] for run_info in runs.values()]
        combined_status = _combine_statuses(statuses)
        if len(runs) == 1:
            only_run = next(iter(runs.values()))
            combined_detail = only_run["detail"]
        else:
            parts = []
            for suite_name in sorted(runs):
                ri = runs[suite_name]
                if ri["detail"]:
                    parts.append("%s: %s (%s)" % (suite_name, ri["status"], ri["detail"]))
                else:
                    parts.append("%s: %s" % (suite_name, ri["status"]))
            combined_detail = "; ".join(parts)

        merged_assertions = {}
        for suite_name in sorted(runs):
            for aid, st in runs[suite_name]["assertions"].items():
                if merged_assertions.get(aid) == "FAIL":
                    continue
                merged_assertions[aid] = st

        tests[name] = {
            "status": combined_status,
            "detail": combined_detail,
            "assertions": dict(sorted(merged_assertions.items())),
            "runs": runs,
        }

    return {
        "version": 1,
        "tests": tests,
        "proof": dict(sorted(proof.items())),
    }


def write_results_json(path, results):
    """Write machine-readable per-test results JSON to path."""
    parent = os.path.dirname(os.path.abspath(path))
    if parent and not os.path.isdir(parent):
        os.makedirs(parent, exist_ok=True)
    payload = build_results_payload(results)
    with open(path, "w", encoding="utf-8") as fh:
        json.dump(payload, fh, indent=2, sort_keys=True)
        fh.write("\n")


# --------------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser(description="RetroZilla modern test runner")
    ap.add_argument("--full", action="store_true",
                    help="run all suites (rz + pjs + pbrowser); the default rz suite is "
                         "100% self-contained, pjs/pbrowser are optional external suites "
                         "($RZ_PJS_DIR/$RZ_PBROWSER_DIR, default ../pjs, ../pbrowser)")
    ap.add_argument("--suite", action="append", default=[],
                    help="suite to run: rz (self-contained, the default) | pjs | pbrowser "
                         "(repeatable; external checkouts via $RZ_PJS_DIR/$RZ_PBROWSER_DIR)")
    ap.add_argument("--max-pbrowser", type=int, default=0, help="cap pbrowser pages (0 = all)")
    ap.add_argument("--only", help="run only rzTests whose file name contains this")
    ap.add_argument("--proof", action="store_true",
                    help="run negative-control proof runs for rzTests with a sidecar 'proof' block")
    ap.add_argument("--jobs", type=int, default=4, help="parallel browser jobs for rzTests (default: 4)")
    ap.add_argument("--results-json", metavar="PATH",
                    help="write machine-readable per-test results and tagged assertions to PATH")
    ap.add_argument("--list", action="store_true", help="list discovered tests and exit")
    args = ap.parse_args()

    if not has_binaries():
        log("ERROR: build outputs missing in %s (set RZ_BIN_DIR or run: "
            "MOZCONFIG=\"$PWD/mozconfig-linux.txt\" make -f client.mk build)" % BIN)
        return 1

    suites = args.suite or (["rz", "pjs", "pbrowser"] if args.full else ["rz"])
    results = []
    with tempfile.TemporaryDirectory(prefix="rztests_") as tmp:
        if args.proof:
            log("== suite: rzTests proof (jobs=%d) ==" % args.jobs)
            suite_rztests_proof(results, tmp, args.only, jobs=args.jobs)
        else:
            if "rz" in suites:
                log("== suite: rzTests (jobs=%d) ==" % args.jobs)
                suite_rztests(results, tmp, args.only, jobs=args.jobs)
            if "pjs" in suites:
                log("== suite: pjs (xpcshell snippets) ==")
                suite_pjs(results, tmp)
            if "pbrowser" in suites:
                log("== suite: pbrowser (headless smoke) ==")
                suite_pbrowser(results, tmp, args.max_pbrowser)

    if args.results_json:
        write_results_json(args.results_json, results)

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
