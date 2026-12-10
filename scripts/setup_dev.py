#!/usr/bin/env python3
"""One-command developer and agent environment setup for RetroZilla.

Configures versioned git hooks (.githooks) and checks build/audit tools
so any developer or AI agent on a fresh clone gets identical guardrails.

Usage:
  python3 scripts/setup_dev.py           # configure hooks + check toolchain
  python3 scripts/setup_dev.py --check   # verify only (no git config writes)

Python 3 standard library only.
"""

import argparse
import os
import shutil
import stat
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOKS_DIR = os.path.join(REPO, ".githooks")
EXPECTED_HOOKS = ("pre-commit", "commit-msg", "pre-push")


def git_config_get(key):
    p = subprocess.run(
        ["git", "-C", REPO, "config", "--get", key],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    if p.returncode != 0:
        return ""
    return p.stdout.decode("utf-8", "replace").strip()


def ensure_hooks_executable(check_only):
    problems = []
    for name in EXPECTED_HOOKS:
        path = os.path.join(HOOKS_DIR, name)
        if not os.path.isfile(path):
            problems.append("missing hook file: .githooks/%s" % name)
            continue
        mode = os.stat(path).st_mode
        if not (mode & stat.S_IXUSR):
            if check_only:
                problems.append("hook not executable: .githooks/%s" % name)
            else:
                os.chmod(path, mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
    return problems


def configure_hooks(check_only):
    problems = ensure_hooks_executable(check_only)
    current = git_config_get("core.hooksPath")
    if current != ".githooks":
        if check_only:
            problems.append(
                "git core.hooksPath is %r (expected '.githooks'); "
                "run 'python3 scripts/setup_dev.py'" % (current or "<unset>",)
            )
        else:
            p = subprocess.run(
                ["git", "-C", REPO, "config", "core.hooksPath", ".githooks"],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
            )
            if p.returncode != 0:
                problems.append("failed to set core.hooksPath: %s" %
                                p.stdout.decode("utf-8", "replace").strip())
            else:
                print("OK    configured git core.hooksPath = .githooks")
    else:
        print("OK    git core.hooksPath = .githooks")
    return problems


def check_tools():
    required = [
        ("git", "git"),
        ("python3", "python3"),
        ("make", "build-essential"),
        ("gcc", "build-essential"),
        ("g++", "build-essential"),
        ("zip", "zip"),
    ]
    optional = [
        ("autoconf2.13", "autoconf2.13 (or autoconf-2.13)"),
        ("xvfb-run", "xvfb (required for headless browser tests)"),
        ("i686-w64-mingw32-gcc", "gcc-mingw-w64-i686 (required for Win32 Pentium II cross-build)"),
        ("i686-w64-mingw32-objdump", "binutils-mingw-w64-i686 (required for win95/no_sse audits)"),
        ("ccache", "ccache (recommended for fast rebuilds)"),
    ]
    missing_req = []
    for cmd, pkg in required:
        if shutil.which(cmd):
            print("OK    tool %-24s (%s)" % (cmd, shutil.which(cmd)))
        else:
            print("MISS  tool %-24s (install %s)" % (cmd, pkg))
            missing_req.append(cmd)

    for cmd, pkg in optional:
        found = shutil.which(cmd)
        if not found and cmd == "autoconf2.13":
            found = shutil.which("autoconf-2.13")
        if found:
            print("OK    tool %-24s (%s)" % (cmd, found))
        else:
            print("WARN  tool %-24s not found (%s)" % (cmd, pkg))
    return missing_req


def main():
    ap = argparse.ArgumentParser(description="Configure RetroZilla git hooks and check dev tools")
    ap.add_argument("--check", action="store_true", help="check only without modifying git config")
    args = ap.parse_args()

    problems = configure_hooks(args.check)
    missing_req = check_tools()
    for p in problems:
        print("FAIL ", p)
    if problems or missing_req:
        return 1
    print("SETUP: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
