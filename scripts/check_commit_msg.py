#!/usr/bin/env python3
"""Commit message checker for the .git/hooks/commit-msg hook.

Keeps commits concise and self-contained. Cards live in a personal board outside the
repository, so commit messages must never depend on them.

Usage (git passes the message file path):
    python3 scripts/check_commit_msg.py <message-file>
    python3 scripts/check_commit_msg.py --range nightly..HEAD   (audit existing commits)
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys

TYPES = ("feat", "fix", "perf", "refactor", "docs", "test", "build", "ci", "chore", "revert")
BODY_REQUIRED_TYPES = ("feat", "fix", "perf", "refactor", "build")
SUBJECT_MAX = 72
BODY_LINE_MAX = 100

SUBJECT_RE = re.compile(r"^(?P<type>[a-z]+)(?:\((?P<scope>[^)\s]+)\))?(?P<bang>!)?: (?P<summary>\S.*)$")
CARD_REF_RE = re.compile(r"\bcards?\b[\s:#-]*\d{2,4}\b", re.IGNORECASE)
CARD_TRAILER_RE = re.compile(r"^Card:\s", re.IGNORECASE)
TRAILER_RE = re.compile(r"^[A-Za-z][A-Za-z-]*: \S")
EXEMPT_PREFIXES = ("Merge ", "Revert \"", "fixup! ", "squash! ", "amend! ")


def strip_comments(text):
    """Drop git comment lines (starting with '#') and trailing blank lines."""
    lines = [ln for ln in text.splitlines() if not ln.startswith("#")]
    while lines and not lines[-1].strip():
        lines.pop()
    return lines


def check_message(text):
    """Return a list of problem strings for a commit message (empty means OK)."""
    lines = strip_comments(text)
    if not lines or not lines[0].strip():
        return ["empty commit message"]
    subject = lines[0]
    if subject.startswith(EXEMPT_PREFIXES):
        return []

    problems = []
    m = SUBJECT_RE.match(subject)
    ctype = None
    if not m:
        problems.append(
            "subject must look like 'type(scope): summary' with type in %s: %r"
            % (", ".join(TYPES), subject)
        )
    else:
        ctype = m.group("type")
        if ctype not in TYPES:
            problems.append("unknown type %r (use one of: %s)" % (ctype, ", ".join(TYPES)))
        if m.group("scope") == "kanban":
            problems.append("scope 'kanban' is not allowed: the board is not part of the repository")
        if m.group("summary").endswith("."):
            problems.append("subject must not end with a period")
    if len(subject) > SUBJECT_MAX:
        problems.append("subject is %d characters, limit is %d" % (len(subject), SUBJECT_MAX))

    if len(lines) > 1 and lines[1].strip():
        problems.append("second line must be blank (separates subject from body)")

    body = [ln for ln in lines[2:]] if len(lines) > 2 else []
    body_text = [ln for ln in body if ln.strip() and not TRAILER_RE.match(ln)]
    if ctype in BODY_REQUIRED_TYPES and not body_text:
        problems.append(
            "type %r needs a short body (1 to 3 lines) explaining why the change was made" % ctype
        )

    for i, ln in enumerate(body, start=3):
        if len(ln) > BODY_LINE_MAX and not TRAILER_RE.match(ln) and "://" not in ln:
            problems.append("line %d is %d characters, limit is %d" % (i, len(ln), BODY_LINE_MAX))

    for i, ln in enumerate(lines, start=1):
        if "\u2014" in ln:
            problems.append("line %d contains an em-dash (U+2014); use commas, colons, or parentheses" % i)
        if CARD_REF_RE.search(ln) or CARD_TRAILER_RE.match(ln):
            problems.append(
                "line %d references a card number; commits must be self-contained "
                "(cards live outside the repository)" % i
            )
    return problems


def check_range(rev_range):
    """Audit existing commits in a range; returns the number of failing commits."""
    out = subprocess.check_output(["git", "log", "--format=%H%x00%B%x01", rev_range]).decode("utf-8", "replace")
    bad = 0
    for rec in out.split("\x01"):
        rec = rec.strip("\n")
        if not rec:
            continue
        sha, _, msg = rec.partition("\x00")
        probs = check_message(msg)
        if probs:
            bad += 1
            print("%s: %s" % (sha[:8], msg.splitlines()[0] if msg else ""))
            for p in probs:
                print("    - " + p)
    return bad


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("message_file", nargs="?")
    ap.add_argument("--range", dest="rev_range", help="audit existing commits, for example nightly..HEAD")
    args = ap.parse_args(argv)
    if args.rev_range:
        bad = check_range(args.rev_range)
        print("%d commit(s) fail the message rules" % bad)
        return 1 if bad else 0
    if not args.message_file:
        ap.error("message_file or --range is required")
    with open(args.message_file, encoding="utf-8", errors="replace") as fh:
        problems = check_message(fh.read())
    if problems:
        sys.stderr.write("commit message rejected:\n")
        for p in problems:
            sys.stderr.write("  - %s\n" % p)
        sys.stderr.write("See AGENTS.md section 5 (Commit Messages). Do not bypass with --no-verify.\n")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
