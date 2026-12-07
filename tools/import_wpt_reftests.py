#!/usr/bin/env python3
"""RetroZilla (card 180): fetch the pinned upstream web-platform-tests (WPT)
reftest suites OUTSIDE the RetroZilla source tree via a shallow, sparse
checkout, so external contributors can run scripts/run_reftests.py and the
scripts/gate.py reftests stage on a fresh clone without the private
../pbrowser sibling repository.

Upstream pin (fetched OUTSIDE the source tree, one-time network fetch):
  repo:       https://github.com/web-platform-tests/wpt.git
  commit:     f779e426f86117581394b3e45e7fcbbbf9e6d795 (see tests/suites.json pins.wpt)
  license:    BSD-3-Clause (see LICENSE.md in the fetched tree)
  local copy: ${RZ_WPT_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla/wpt}

Only the directories needed by the WPT reftest suites are checked out:
  css/css-flexbox  css/CSS2  css/reference  common/  resources/  fonts/
plus the root-level files (LICENSE.md etc., always included in cone mode).

Usage:
  python3 tools/import_wpt_reftests.py [--dest DIR] [--pin SHA] [--no-fetch]
  python3 tools/import_wpt_reftests.py --pin-check [--dest DIR] [--pin SHA]

--pin-check verifies an existing checkout (git rev-parse HEAD, or the
.rz-wpt-pin marker when the tree is not a git checkout) and exits 0/1
without any network access.
Python 3 standard library only.
"""

import argparse
import os
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPSTREAM_URL = "https://github.com/web-platform-tests/wpt.git"
PIN = "f779e426f86117581394b3e45e7fcbbbf9e6d795"
LICENSE = "BSD-3-Clause"
PIN_MARKER = ".rz-wpt-pin"

# Sparse-checkout directories (cone mode) covering the WPT reftest suites and
# the shared support files their absolute /css/... /common/... /resources/...
# URLs resolve against.
SPARSE_DIRS = [
    "css/css-flexbox",
    "css/CSS2",
    "css/reference",
    "common",
    "resources",
    "fonts",
]


def default_dest():
    env = os.environ.get("RZ_WPT_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla", "wpt")


def _git(repo, *args, check=False):
    return subprocess.run(["git", "-C", repo] + list(args),
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True)


def git_head(repo):
    res = _git(repo, "rev-parse", "HEAD")
    if res.returncode != 0:
        return None
    return res.stdout.strip()


def apply_sparse(repo):
    """Restrict the working tree to SPARSE_DIRS (cone mode when available)."""
    res = _git(repo, "sparse-checkout", "init", "--cone")
    if res.returncode == 0:
        res = _git(repo, "sparse-checkout", "set", *SPARSE_DIRS)
        if res.returncode == 0:
            return True
    # Fallback for git without the sparse-checkout subcommand: classic
    # core.sparseCheckout + .git/info/sparse-checkout (non-cone patterns).
    patterns = ["/*", "!/*/"]
    for d in SPARSE_DIRS:
        patterns.append("/%s/" % d)
        patterns.append("/%s/**" % d)
    _git(repo, "config", "core.sparseCheckout", "true")
    info = os.path.join(repo, ".git", "info")
    os.makedirs(info, exist_ok=True)
    with open(os.path.join(info, "sparse-checkout"), "w") as fh:
        fh.write("\n".join(patterns) + "\n")
    return True


def ensure_repo(dest, pin, allow_fetch):
    """Ensure a pinned, sparse WPT checkout lives at dest (outside the source
    tree). Returns the checked-out HEAD commit."""
    abs_dest = os.path.abspath(dest)
    abs_root = os.path.abspath(REPO_ROOT)
    if abs_dest == abs_root or abs_dest.startswith(abs_root + os.sep):
        raise SystemExit(
            "ERROR: WPT checkout MUST live outside the RetroZilla source tree "
            "(got %s inside %s)" % (abs_dest, abs_root)
        )

    have_git = os.path.isdir(os.path.join(abs_dest, ".git"))
    if not have_git:
        if not allow_fetch:
            raise SystemExit(
                "ERROR: %s does not exist and --no-fetch was set "
                "(run without --no-fetch to fetch the pinned WPT tree)" % abs_dest
            )
        os.makedirs(abs_dest, exist_ok=True)
        print("Fetching web-platform-tests pin %s into %s ..." % (pin, abs_dest),
              flush=True)
        subprocess.run(["git", "init", "-q", abs_dest], check=True)
        subprocess.run(["git", "-C", abs_dest, "remote", "add", "origin",
                        UPSTREAM_URL], check=True)
        apply_sparse(abs_dest)
        res = _git(abs_dest, "fetch", "--depth", "1", "origin", pin)
        if res.returncode == 0:
            subprocess.run(["git", "-C", abs_dest, "checkout", "-q", "FETCH_HEAD"],
                           check=True)
        else:
            # Fallback: shallow clone of the default branch (pin check below
            # will warn loudly if it is not the pinned commit).
            print("direct pin fetch failed; falling back to shallow clone of HEAD",
                  file=sys.stderr)
            subprocess.run(["rm", "-rf", abs_dest], check=True)
            subprocess.run(["git", "clone", "--depth", "1", "--filter=blob:none",
                            "--sparse", UPSTREAM_URL, abs_dest], check=True)
            subprocess.run(["git", "-C", abs_dest, "sparse-checkout", "set",
                            *SPARSE_DIRS], check=True)
    else:
        head = git_head(abs_dest)
        if head != pin:
            if not allow_fetch:
                raise SystemExit(
                    "ERROR: %s HEAD is %s, expected pin %s (--no-fetch set)"
                    % (abs_dest, head, pin)
                )
            print("checkout at %s is %s; fetching pin %s ..." % (abs_dest, head, pin),
                  flush=True)
            apply_sparse(abs_dest)
            res = _git(abs_dest, "fetch", "--depth", "1", "origin", pin)
            if res.returncode == 0:
                subprocess.run(["git", "-C", abs_dest, "checkout", "-q", "FETCH_HEAD"],
                               check=True)
            else:
                raise SystemExit(
                    "ERROR: could not fetch pin %s into %s" % (pin, abs_dest)
                )
        else:
            apply_sparse(abs_dest)
            _git(abs_dest, "checkout", "-q", "HEAD")

    head = git_head(abs_dest)
    if head != pin:
        print("WARNING: %s HEAD is %s (expected pin %s)" % (abs_dest, head, pin),
              file=sys.stderr)
    # Marker so non-git copies of the tree (tarballs, CI caches) can still be
    # pin-verified by scripts/run_reftests.py and --pin-check.
    with open(os.path.join(abs_dest, PIN_MARKER), "w") as fh:
        fh.write(head + "\n")
    return head


def pin_check(dest, pin):
    """Verify an existing checkout against the pin without network access.
    Returns 0 when verified, 1 otherwise."""
    abs_dest = os.path.abspath(dest)
    if not os.path.isdir(abs_dest):
        print("PIN-CHECK FAIL: %s does not exist" % abs_dest)
        return 1
    if os.path.isdir(os.path.join(abs_dest, ".git")):
        head = git_head(abs_dest)
        if head == pin:
            print("PIN-CHECK OK: %s git HEAD %s == pin" % (abs_dest, head))
            return 0
        print("PIN-CHECK FAIL: %s git HEAD %s != pin %s" % (abs_dest, head, pin))
        return 1
    marker = os.path.join(abs_dest, PIN_MARKER)
    if os.path.isfile(marker):
        with open(marker) as fh:
            head = fh.read().strip()
        if head == pin:
            print("PIN-CHECK OK: %s marker %s == pin" % (abs_dest, head))
            return 0
        print("PIN-CHECK FAIL: %s marker %s != pin %s" % (abs_dest, head, pin))
        return 1
    print("PIN-CHECK FAIL: %s is neither a git checkout nor has %s" % (abs_dest, PIN_MARKER))
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--dest", default=default_dest(),
                    help="WPT checkout dir outside the source tree "
                         "(default: $RZ_WPT_DIR or ~/.cache/retrozilla/wpt)")
    ap.add_argument("--pin", default=PIN, help="expected upstream commit SHA")
    ap.add_argument("--pin-check", action="store_true",
                    help="only verify an existing checkout against the pin; no fetch")
    ap.add_argument("--no-fetch", action="store_true",
                    help="fail instead of fetching if dest is missing/not at pin")
    args = ap.parse_args()

    if args.pin_check:
        return pin_check(args.dest, args.pin)

    head = ensure_repo(args.dest, args.pin, allow_fetch=not args.no_fetch)
    print("WPT reftest suites ready at %s" % os.path.abspath(args.dest))
    print("  pin:     %s (%s)" % (head, "OK" if head == args.pin else "MISMATCH"))
    print("  license: %s (LICENSE.md in the fetched tree)" % LICENSE)
    print("  sparse:  %s" % ", ".join(SPARSE_DIRS))
    print("Run reftests against it with:  RZ_WPT_DIR=%s python3 scripts/run_reftests.py --suite css-flexbox-subset"
          % os.path.abspath(args.dest))
    return 0 if head == args.pin else 1


if __name__ == "__main__":
    sys.exit(main())
