#!/usr/bin/env python3
"""RetroZilla single verification gate (kanban card 116).

Runs every gate stage and prints one line per stage:
    PASS     stage ran and succeeded
    FAIL     stage ran and failed (blocks the card)
    NOT RUN  stage could not run here (missing toolchain/corpus); NEVER a pass

Usage:
  python3 scripts/gate.py                 # all stages, no card checks
  python3 scripts/gate.py --card 099      # also verify the card file: no unchecked
                                          # acceptance boxes, no known_fail entries
                                          # pointing at the card
  python3 scripts/gate.py --stage build   # run one stage only

Stages:
  vc6       scripts/check_vc6_compat.py --diff-range nightly..HEAD
  build     MOZCONFIG=mozconfig-linux.txt make -f client.mk build (Linux GCC)
  tests     scripts/run_modern_tests.py (rzTests js+browser, htm assertions)
  reftests  fast reftest subset via scripts/run_reftests.py (NOT RUN until 111)
  win95     scripts/check_win95_imports.py on a Win32 tree (NOT RUN without one)

Exit code: 0 only if no stage is FAIL and (with --card) the card is clean.
Python 3 standard library only.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RZTESTS = os.path.join(REPO, "rzTests")
EXPECTED_JSON = os.path.join(RZTESTS, "expected-results.json")
KANBAN = os.path.join(REPO, "kanban")

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from run_modern_tests import load_expected_results


def run(cmd, cwd=REPO, env=None, timeout=3600):
    try:
        p = subprocess.run(cmd, cwd=cwd, env=env, timeout=timeout,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return p.returncode, p.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode("utf-8", "replace")
        return 124, out + "\n<TIMEOUT>"


def stage_vc6():
    rc, out = run([sys.executable, "scripts/check_vc6_compat.py",
                   "--diff-range", "nightly..HEAD"])
    return rc == 0, "exit=%s" % rc


def stage_build():
    env = dict(os.environ, MOZCONFIG=os.path.join(REPO, "mozconfig-linux.txt"))
    rc, out = run(["make", "-f", "client.mk", "build"], env=env, timeout=3600)
    # client.mk dirties .mozconfig.mk; restore it so the tree stays clean
    run(["git", "checkout", "--", ".mozconfig.mk"])
    try:
        os.remove(os.path.join(REPO, ".mozconfig.out"))
    except OSError:
        pass
    return rc == 0, "exit=%s" % rc


def stage_tests():
    rc, out = run([sys.executable, "scripts/run_modern_tests.py"], timeout=3600)
    return rc == 0, "exit=%s" % rc


def stage_reftests():
    script = os.path.join(REPO, "scripts", "run_reftests.py")
    if not os.path.isfile(script):
        return None, "scripts/run_reftests.py does not exist yet (card 111)"
    rc, out = run([sys.executable, "scripts/run_reftests.py", "--fast"], timeout=1800)
    return rc == 0, "exit=%s" % rc


def stage_win95():
    script = os.path.join(REPO, "scripts", "check_win95_imports.py")
    win32 = None
    for cand in ("obj-win32-release", "obj-win32-pentium2"):
        p = os.path.join(REPO, cand, "dist", "bin")
        if os.path.isdir(p):
            win32 = p
            break
    if win32 is None:
        return None, "no Win32 build tree (obj-win32-release or obj-win32-pentium2) on this machine"
    rc, out = run([sys.executable, script, win32])
    return rc == 0, "exit=%s (%s)" % (rc, os.path.basename(os.path.dirname(os.path.dirname(win32))))


STAGES = [
    ("vc6", stage_vc6),
    ("build", stage_build),
    ("tests", stage_tests),
    ("reftests", stage_reftests),
    ("win95", stage_win95),
]


def check_card(card_id):
    """A card may not be called done while its acceptance boxes are unchecked
    or known_fail still lists it. Returns (clean, problems)."""
    problems = []
    card_file = None
    for lane in ("02-in-progress", "03-review"):
        d = os.path.join(KANBAN, lane)
        if not os.path.isdir(d):
            continue
        for f in os.listdir(d):
            if f.startswith(card_id + "-"):
                card_file = os.path.join(d, f)
    if card_file is None:
        problems.append("card file %s-* not found in 02-in-progress/ or 03-review/" % card_id)
    else:
        text = open(card_file, encoding="utf-8").read()
        for line in text.splitlines():
            if re.match(r"\s*- \[ \]", line):
                problems.append("unchecked acceptance box: %s" % line.strip())
    if os.path.isfile(EXPECTED_JSON):
        try:
            known = load_expected_results(RZTESTS).get("known_fail", {})
        except ValueError as e:
            problems.append("expectations error: %s" % e)
            known = {}
        listed = [name for name, card in known.items() if str(card) == str(card_id)]
        if listed:
            problems.append("known_fail still lists: %s" % ", ".join(sorted(listed)))
    return not problems, problems


def main():
    ap = argparse.ArgumentParser(description="RetroZilla single gate (card 116)")
    ap.add_argument("--card", help="card id (e.g. 099) to check for done-readiness")
    ap.add_argument("--stage", help="run only this stage")
    args = ap.parse_args()

    stages = STAGES if not args.stage else [s for s in STAGES if s[0] == args.stage]
    if args.stage and not stages:
        print("unknown stage: %s" % args.stage)
        return 2

    failed = False
    t_all = time.time()
    for name, fn in stages:
        t0 = time.time()
        ok, detail = fn()
        dt = time.time() - t0
        if ok is None:
            print("NOT RUN  %-9s %s (%.1fs)" % (name, detail, dt))
        elif ok:
            print("PASS     %-9s %s (%.1fs)" % (name, detail, dt))
        else:
            print("FAIL     %-9s %s (%.1fs)" % (name, detail, dt))
            failed = True

    if args.card:
        clean, problems = check_card(args.card)
        if clean:
            print("PASS     card %-4s acceptance boxes checked, no known_fail entries" % args.card)
        else:
            for p in problems:
                print("FAIL     card %-4s %s" % (args.card, p))
            failed = True

    print("GATE: %s (total %.1fs)" % ("FAIL" if failed else "PASS (NOT RUN stages are not passes)", time.time() - t_all))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
