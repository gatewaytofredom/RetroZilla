#!/usr/bin/env python3
"""RetroZilla (card 114): run the pinned Test262 JS conformance subset against
xpcshell and enforce the expectations ratchet in tests/expectations/test262.txt.

Cases come from tools/import_test262.py.  The cases JSON is located via
$RZ_TEST262_CASES, else the per-user cache
${RZ_CACHE_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla}/test262-cases.json,
else the legacy /tmp/rz-test262-cases.json (card 183).
Parser/runtime crashes (signals / abnormal exits) and hangs (timeouts) are
tracked and reported separately from PASS / FAIL.

Usage:
  python3 scripts/run_test262.py [--bin DIR] [--cases JSON] [--update-expectations]
                                 [--timeout SEC] [--jobs N] [--filter SUBSTR] [-v]

Env overrides: RZ_TEST262_CASES (cases JSON), RZ_BIN_DIR (build bin dir,
default for --bin).

Exit codes:
  0 = ratchet OK (no lost PASS, no new CRASH/TIMEOUT, no missing baseline cases)
  1 = regression (lost PASS, new CRASH/TIMEOUT, or missing baseline cases)
  2 = NOT RUN (missing cases JSON or missing xpcshell binary)
"""

import argparse
import collections
import concurrent.futures
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BIN = (os.environ.get("RZ_BIN_DIR")
               or os.path.join(REPO, "obj-linux-release", "dist", "bin"))
LEGACY_CASES = "/tmp/rz-test262-cases.json"
DEFAULT_EXPECT = os.path.join(REPO, "tests", "expectations", "test262.txt")


def cache_base():
    """Per-user RetroZilla cache dir (card 180/183 pattern)."""
    env = os.environ.get("RZ_CACHE_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla")


def default_cases():
    return os.path.join(cache_base(), "test262-cases.json")


def resolve_cases():
    """Locate the Test262 cases JSON (card 183): $RZ_TEST262_CASES first,
    then the per-user cache, then the legacy /tmp file.  Returns the cache
    path when none exists, so error messages point at the canonical location."""
    env = os.environ.get("RZ_TEST262_CASES")
    if env:
        return os.path.abspath(env)
    candidates = [default_cases(), LEGACY_CASES]
    for cand in candidates:
        if os.path.isfile(cand):
            return cand
    return candidates[0]

HARNESS_MARKER = "__RZ_HARNESS_OK__"
ASYNC_COMPLETE = "Test262:AsyncTestComplete"
ASYNC_FAILURE = "Test262:AsyncTestFailure"
DONOTEVAL_MARKER = "Test262: This statement should not be evaluated."

SIG_NAMES = {}
for _name in dir(signal):
    if _name.startswith("SIG") and not _name.startswith("SIG_"):
        _val = getattr(signal, _name)
        if isinstance(_val, int):
            SIG_NAMES[_val] = _name

FILE_LINE_RE = re.compile(r"^/tmp/[^:]+:\d+:\s*")


def format_signal(rc):
    if rc < 0:
        sig = -rc
        return "%s(sig=%d)" % (SIG_NAMES.get(sig, "SIG%d" % sig), sig)
    if rc >= 128:
        sig = rc - 128
        return "%s(rc=%d)" % (SIG_NAMES.get(sig, "SIG%d" % sig), rc)
    return "rc=%d" % rc


def summarize_error(output, expected_neg=None):
    """Extract a concise, normalized one-line failure reason for clustering."""
    lines = [
        ln.strip() for ln in output.splitlines()
        if ln.strip() and ln.strip() != HARNESS_MARKER
    ]
    if not lines:
        if expected_neg:
            return "expected %s (%s) but exited 0" % (
                expected_neg.get("type", "error"),
                expected_neg.get("phase", "any"),
            )
        return "empty error output"
    for ln in lines:
        if ASYNC_FAILURE in ln:
            return ln
    for ln in lines:
        cleaned = FILE_LINE_RE.sub("", ln)
        if any(tok in cleaned for tok in (
            "SyntaxError:", "TypeError:", "ReferenceError:", "RangeError:",
            "URIError:", "EvalError:", "Test262Error:", "uncaught exception:",
        )):
            return cleaned[:120]
    return FILE_LINE_RE.sub("", lines[0])[:120]


def normalize_cluster(reason):
    """Normalize per-test details so related failures group cleanly."""
    r = re.sub(r"Expected SameValue\(.*?\)", "Expected SameValue(...)", reason)
    r = re.sub(r"'[^']*'", "'...'", r)
    r = re.sub(r'"[^"]*"', '"..."', r)
    r = re.sub(r"\b\d+\b", "N", r)
    return r[:100]


def classify_result(case, rc, timed_out, output):
    """Classify one xpcshell execution into PASS / FAIL / CRASH / TIMEOUT."""
    if timed_out:
        return "TIMEOUT", "timeout"

    # Signals (<0), shell-wrapped signals (>=128), or unexpected non-JS exit codes
    if rc < 0 or rc >= 128 or rc not in (0, 3):
        return "CRASH", format_signal(rc)

    flags = case.get("flags") or []
    is_raw = "raw" in flags
    is_async = "async" in flags
    negative = case.get("negative")

    if not is_raw and HARNESS_MARKER not in output:
        return "FAIL", "harness failed: " + summarize_error(output)

    if negative:
        phase = negative.get("phase", "")
        exp_type = negative.get("type", "")
        if rc != 3:
            return "FAIL", "expected %s (%s) but exited 0" % (
                exp_type or "error", phase or "any"
            )
        if DONOTEVAL_MARKER in output:
            return "FAIL", "evaluated past $DONOTEVALUATE (expected %s at %s)" % (
                exp_type or "error", phase or "parse"
            )
        if phase in ("parse", "early"):
            if "Test262Error:" in output:
                return "FAIL", "threw Test262Error instead of parse %s" % (exp_type or "error")
            if exp_type and (exp_type not in output):
                return "FAIL", "wrong parse error (expected %s): %s" % (
                    exp_type, summarize_error(output, negative)
                )
            return "PASS", ""
        # runtime (or unspecified phase) negative test
        if exp_type == "Test262Error":
            if "Test262Error:" in output:
                return "PASS", ""
            return "FAIL", "expected Test262Error: " + summarize_error(output, negative)
        if "Test262Error:" in output:
            return "FAIL", "threw Test262Error instead of %s" % (exp_type or "error")
        if exp_type and (exp_type not in output):
            return "FAIL", "wrong runtime error (expected %s): %s" % (
                exp_type, summarize_error(output, negative)
            )
        return "PASS", ""

    # Positive test
    if rc != 0:
        return "FAIL", summarize_error(output)
    if ASYNC_FAILURE in output:
        return "FAIL", summarize_error(output)
    if is_async and ASYNC_COMPLETE not in output:
        return "FAIL", "async test did not call $DONE()"
    return "PASS", ""


def run_one_case(idx, case, harness_map, xpcshell, env, tmp_dir, timeout_s):
    flags = case.get("flags") or []
    is_raw = "raw" in flags
    is_async = "async" in flags
    only_strict = "onlyStrict" in flags

    test_path = os.path.join(tmp_dir, "t_%04d.js" % idx)
    src = case["source"]
    if only_strict and not src.lstrip().startswith(('"use strict"', "'use strict'")):
        src = '"use strict";\n' + src
    with open(test_path, "w", encoding="utf-8") as fh:
        fh.write(src)

    harness_path = None
    cmd = [xpcshell]
    if not is_raw:
        parts = [harness_map["sta.js"], harness_map["assert.js"]]
        if is_async and "doneprintHandle.js" in harness_map:
            parts.append(harness_map["doneprintHandle.js"])
        for inc in case.get("includes") or []:
            if inc in ("sta.js", "assert.js", "doneprintHandle.js"):
                continue
            if inc in harness_map:
                parts.append(harness_map[inc])
        parts.append('print("%s");\n' % HARNESS_MARKER)
        harness_path = os.path.join(tmp_dir, "h_%04d.js" % idx)
        with open(harness_path, "w", encoding="utf-8") as fh:
            fh.write("\n".join(parts))
        cmd.extend(["-f", harness_path])

    cmd.append(test_path)

    timed_out = False
    rc = 0
    output = ""
    try:
        proc = subprocess.run(
            cmd,
            env=env,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=timeout_s,
        )
        rc = proc.returncode
        output = proc.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as exc:
        timed_out = True
        raw_out = exc.stdout or b""
        if isinstance(raw_out, bytes):
            output = raw_out.decode("utf-8", "replace")
        else:
            output = str(raw_out)
    finally:
        try:
            os.unlink(test_path)
        except OSError:
            pass
        if harness_path:
            try:
                os.unlink(harness_path)
            except OSError:
                pass

    status, detail = classify_result(case, rc, timed_out, output)
    return case["id"], case.get("category", "unknown"), status, detail


def load_expectations(path):
    exp = {}
    if not os.path.isfile(path):
        return exp, False
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            s = line.strip()
            if not s or s.startswith("#"):
                continue
            parts = s.split("\t")
            if len(parts) >= 2:
                exp[parts[0]] = parts[1]
    return exp, True


def write_expectations(path, results, meta, counts):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("# Test262 JS conformance expectations (card 114)\n")
        fh.write("# upstream: %s\n" % meta.get("repo", "https://github.com/tc39/test262.git"))
        fh.write("# upstream pin: %s (%s)\n" % (
            meta.get("pin", "unknown"),
            meta.get("license", "BSD-3-Clause"),
        ))
        fh.write("# counts: PASS=%d FAIL=%d CRASH=%d TIMEOUT=%d total=%d\n" % (
            counts["PASS"], counts["FAIL"], counts["CRASH"], counts["TIMEOUT"],
            len(results),
        ))
        for cid in sorted(results):
            fh.write("%s\t%s\n" % (cid, results[cid]))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--bin", default=DEFAULT_BIN,
                    help="directory containing xpcshell (default: $RZ_BIN_DIR or "
                         "obj-linux-release/dist/bin)")
    ap.add_argument("--cases", default=None,
                    help="JSON cases file produced by tools/import_test262.py "
                         "(default: $RZ_TEST262_CASES, per-user cache, then /tmp)")
    ap.add_argument("--expectations", default=DEFAULT_EXPECT,
                    help="ratchet baseline file")
    ap.add_argument("--update-expectations", action="store_true",
                    help="write/update expectations baseline from this run")
    ap.add_argument("--timeout", type=float, default=5.0,
                    help="per-test timeout in seconds (default: 5.0)")
    ap.add_argument("--jobs", type=int, default=4,
                    help="parallel xpcshell workers (default: 4)")
    ap.add_argument("--filter", default="",
                    help="run only test ids containing SUBSTR")
    ap.add_argument("-v", "--verbose", action="store_true",
                    help="print status for every test")
    args = ap.parse_args()

    cases_path = args.cases or resolve_cases()
    if not os.path.isfile(cases_path):
        print("NOT RUN: no Test262 cases JSON (checked $RZ_TEST262_CASES, %s, %s)"
              % (default_cases(), LEGACY_CASES))
        print("run: python3 tools/import_test262.py  # auto-fetches the pin, writes %s"
              % default_cases())
        return 2

    bin_dir = os.path.abspath(args.bin)
    xpcshell = os.path.join(bin_dir, "xpcshell")
    if not os.path.isfile(xpcshell):
        print("NOT RUN: xpcshell binary missing at %s" % xpcshell)
        return 2

    with open(cases_path, encoding="utf-8") as fh:
        data = json.load(fh)

    harness_map = data["harness"]
    all_cases = data["cases"]
    if args.filter:
        cases = [c for c in all_cases if args.filter in c["id"]]
    else:
        cases = all_cases

    if not cases:
        print("NOT RUN: 0 cases matched")
        return 2

    env = dict(os.environ)
    env["MOZILLA_FIVE_HOME"] = bin_dir
    prev_ld = env.get("LD_LIBRARY_PATH", "")
    env["LD_LIBRARY_PATH"] = bin_dir + (":" + prev_ld if prev_ld else "")

    t0 = time.monotonic()
    tmp_dir = tempfile.mkdtemp(prefix="rz_test262_")
    results = {}
    details = {}
    cat_stats = collections.defaultdict(lambda: {"PASS": 0, "FAIL": 0, "CRASH": 0, "TIMEOUT": 0})
    counts = {"PASS": 0, "FAIL": 0, "CRASH": 0, "TIMEOUT": 0}
    fail_clusters = collections.Counter()

    try:
        workers = max(1, args.jobs)
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            futs = [
                pool.submit(
                    run_one_case, i, c, harness_map, xpcshell, env, tmp_dir, args.timeout
                )
                for i, c in enumerate(cases)
            ]
            for fut in concurrent.futures.as_completed(futs):
                cid, cat, status, detail = fut.result()
                results[cid] = status
                details[cid] = detail
                counts[status] += 1
                cat_stats[cat][status] += 1
                if status == "FAIL":
                    fail_clusters[normalize_cluster(detail)] += 1
    finally:
        shutil.rmtree(tmp_dir, ignore_errors=True)

    elapsed = time.monotonic() - t0

    exp, baseline_exists = load_expectations(args.expectations)

    lost_pass = []
    new_crash = []
    new_timeout = []
    improved = []
    missing = []

    for cid in sorted(results):
        st = results[cid]
        old = exp.get(cid)
        tag = st
        if baseline_exists and not args.update_expectations:
            if old == "PASS" and st != "PASS":
                lost_pass.append((cid, st, details[cid]))
                tag = "REGRESSED(%s)" % st
            elif st == "CRASH" and old != "CRASH":
                new_crash.append((cid, details[cid]))
                tag = "NEW_CRASH"
            elif st == "TIMEOUT" and old != "TIMEOUT":
                new_timeout.append((cid, details[cid]))
                tag = "NEW_TIMEOUT"
            elif old is not None and old != "PASS" and st == "PASS":
                improved.append((cid, old))
                tag = "IMPROVED"
        if args.verbose or tag not in ("PASS", "FAIL"):
            suffix = ("  # " + details[cid]) if details[cid] else ""
            print("%-16s %s%s" % (tag, cid, suffix))

    if baseline_exists and not args.update_expectations and not args.filter:
        for cid in sorted(exp):
            if cid not in results:
                missing.append(cid)

    # Always list CRASH and TIMEOUT cases explicitly so they are never hidden
    crashes = [(cid, details[cid]) for cid in sorted(results) if results[cid] == "CRASH"]
    timeouts = [(cid, details[cid]) for cid in sorted(results) if results[cid] == "TIMEOUT"]
    if crashes:
        print("\nCRASHES (%d):" % len(crashes))
        for cid, det in crashes:
            print("  CRASH    %s  # %s" % (cid, det))
    if timeouts:
        print("\nTIMEOUTS (%d):" % len(timeouts))
        for cid, det in timeouts:
            print("  TIMEOUT  %s  # %s" % (cid, det))

    print("\nTest262 summary (pin %s, %s, %.2fs):" % (
        data.get("pin", "unknown")[:12], data.get("license", "BSD-3-Clause"), elapsed
    ))
    print("  PASS:    %4d" % counts["PASS"])
    print("  FAIL:    %4d" % counts["FAIL"])
    print("  CRASH:   %4d" % counts["CRASH"])
    print("  TIMEOUT: %4d" % counts["TIMEOUT"])
    print("  TOTAL:   %4d" % len(results))

    print("\nBy category:")
    for cat in sorted(cat_stats):
        cs = cat_stats[cat]
        tot = cs["PASS"] + cs["FAIL"] + cs["CRASH"] + cs["TIMEOUT"]
        print("  %-24s PASS=%3d  FAIL=%3d  CRASH=%2d  TIMEOUT=%2d  (total=%3d)" % (
            cat, cs["PASS"], cs["FAIL"], cs["CRASH"], cs["TIMEOUT"], tot
        ))

    if fail_clusters:
        print("\nTop failure clusters:")
        for reason, cnt in fail_clusters.most_common(12):
            print("  %4dx  %s" % (cnt, reason))

    if (args.update_expectations or not baseline_exists) and not args.filter:
        write_expectations(args.expectations, results, data, counts)
        print("\nwrote baseline %s (%d cases)" % (args.expectations, len(results)))
        return 0

    if improved:
        print("\nIMPROVED (%d cases now PASS; run --update-expectations to lock in):" % len(improved))
        for cid, old in improved[:20]:
            print("  %s (was %s)" % (cid, old))

    if lost_pass or new_crash or new_timeout or missing:
        print("\nRESULT: FAIL ratchet (%d lost PASS, %d new CRASH, %d new TIMEOUT, %d missing)" % (
            len(lost_pass), len(new_crash), len(new_timeout), len(missing)
        ))
        return 1

    print("\nRESULT: PASS ratchet (%d PASS, %d known FAIL, %d known CRASH, %d known TIMEOUT)" % (
        counts["PASS"], counts["FAIL"], counts["CRASH"], counts["TIMEOUT"]
    ))
    return 0


if __name__ == "__main__":
    sys.exit(main())
