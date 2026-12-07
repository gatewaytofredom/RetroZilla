#!/usr/bin/env python3
"""RetroZilla (card 113, card 183): parse html5lib-tests tree-construction
.dat files into a JSON case file consumed by scripts/run_html_tests.py.

Upstream pin (fetched OUTSIDE the source tree, one-time network fetch):
  repo:   https://github.com/html5lib/html5lib-tests.git
  commit: 9329e64694e7835d0dcff9811e22856ef6ad16f9
          (last commit still carrying tree-construction/ before it moved
          to WPT; 2026-06-20)
  license: MIT (see LICENSE in the fetched tree)
  local copy: ${RZ_CACHE_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla}/html5lib-tests
              (legacy /tmp/rz-html5lib/html5lib-tests is still used if present)

The pinned checkout is fetched automatically (shallow, one-time network fetch)
when missing, so this importer is self-contained on any machine, matching
tools/import_test262.py (card 183).

Usage:
  python3 tools/import_html5lib.py [SRC_DIR] [OUT.json]
  python3 tools/import_html5lib.py --repo-dir DIR --out OUT.json [--no-fetch]

Defaults: SRC_DIR = <repo>/tree-construction, OUT = per-user cache
${RZ_CACHE_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla}/html5lib-cases.json
"""
import argparse
import json
import os
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPSTREAM_URL = "https://github.com/html5lib/html5lib-tests.git"
PIN = "9329e64694e7835d0dcff9811e22856ef6ad16f9"
LICENSE = "MIT"
LEGACY_REPO = "/tmp/rz-html5lib/html5lib-tests"


def cache_base():
    """Per-user RetroZilla cache dir (card 180/183 pattern)."""
    env = os.environ.get("RZ_CACHE_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla")


def default_repo_dir():
    """html5lib-tests checkout: legacy /tmp copy if present, else the cache."""
    if os.path.isdir(os.path.join(LEGACY_REPO, ".git")) or os.path.isdir(
            os.path.join(LEGACY_REPO, "tree-construction")):
        return LEGACY_REPO
    return os.path.join(cache_base(), "html5lib-tests")


def default_out():
    return os.path.join(cache_base(), "html5lib-cases.json")


def ensure_repo(repo_dir, pin, allow_fetch):
    """Ensure the html5lib-tests checkout exists outside the source tree,
    shallow-fetching the pinned commit when missing (card 183)."""
    abs_repo = os.path.abspath(repo_dir)
    abs_root = os.path.abspath(REPO_ROOT)
    if abs_repo == abs_root or abs_repo.startswith(abs_root + os.sep):
        raise SystemExit(
            "ERROR: html5lib-tests checkout MUST live outside the RetroZilla "
            "source tree (got %s inside %s)" % (abs_repo, abs_root)
        )

    git_dir = os.path.join(abs_repo, ".git")
    if not os.path.isdir(git_dir):
        if not allow_fetch:
            raise SystemExit(
                "ERROR: %s does not exist and --no-fetch was set" % abs_repo
            )
        os.makedirs(abs_repo, exist_ok=True)
        print("Fetching html5lib-tests pin %s into %s ..." % (pin, abs_repo), flush=True)
        subprocess.run(["git", "init", "-q", abs_repo], check=True)
        subprocess.run(
            ["git", "-C", abs_repo, "remote", "add", "origin", UPSTREAM_URL],
            check=True,
        )
        res = subprocess.run(
            ["git", "-C", abs_repo, "fetch", "--depth", "1", "origin", pin]
        )
        if res.returncode == 0:
            subprocess.run(
                ["git", "-C", abs_repo, "checkout", "-q", "FETCH_HEAD"],
                check=True,
            )
        else:
            # Fallback to shallow clone of the default branch
            subprocess.run(["rm", "-rf", abs_repo], check=True)
            subprocess.run(
                ["git", "clone", "--depth", "1", UPSTREAM_URL, abs_repo],
                check=True,
            )

    head = subprocess.check_output(
        ["git", "-C", abs_repo, "rev-parse", "HEAD"],
        text=True,
    ).strip()
    if head != pin:
        print(
            "WARNING: %s HEAD is %s (expected pin %s)" % (abs_repo, head, pin),
            file=sys.stderr,
        )
    return head


def parse_dat(path):
    """Parse one .dat file into a list of cases.
    Each case: {"input": str, "expected": [lines], "fragment": bool}.
    Only #data/#document pairs are kept; #errors sections are ignored
    (Gecko 1.8.1 predates error recovery spec compliance)."""
    cases = []
    data = None
    expected = None
    section = None
    fragment = False
    with open(path, encoding="utf-8") as fh:
        for raw in fh:
            line = raw.rstrip("\n")
            if line.startswith("#"):
                key = line[1:].strip().lower()
                if key == "data":
                    if data is not None and expected is not None:
                        cases.append({"input": "\n".join(data),
                                      "expected": expected,
                                      "fragment": fragment})
                    data, expected, fragment = [], None, False
                    section = "data"
                elif key == "document":
                    section = "document"
                elif key == "document-fragment":
                    section = "document"
                    fragment = True
                elif key in ("errors", "new-errors", "script-on", "script-off",
                             "scripting", "expected-html"):
                    section = None if key in ("errors", "new-errors") else section
                    if key in ("errors", "new-errors"):
                        section = None
                continue
            if section == "data":
                data.append(line)
            elif section == "document":
                if expected is None:
                    expected = []
                expected.append(line)
    if data is not None and expected is not None:
        cases.append({"input": "\n".join(data), "expected": expected,
                      "fragment": fragment})
    return cases


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("src", nargs="?", default=None,
                    help="tree-construction dir (default: <repo>/tree-construction)")
    ap.add_argument("out", nargs="?", default=None,
                    help="output JSON cases path (default: per-user cache)")
    ap.add_argument("--repo-dir", default=None,
                    help="html5lib-tests checkout (default: legacy /tmp copy if "
                         "present, else the per-user cache)")
    ap.add_argument("--out", dest="out_opt", default=None,
                    help="output JSON cases path (overrides positional OUT)")
    ap.add_argument("--pin", default=PIN, help="expected upstream commit SHA")
    ap.add_argument("--no-fetch", action="store_true",
                    help="fail instead of cloning if the checkout is missing")
    args = ap.parse_args()

    repo_dir = args.repo_dir or default_repo_dir()
    src = args.src
    if src is None:
        src = os.path.join(repo_dir, "tree-construction")
    out = args.out_opt or args.out or default_out()

    if not os.path.isdir(src):
        # Auto-fetch the pinned checkout (card 183), then re-derive src.
        ensure_repo(repo_dir, args.pin, allow_fetch=not args.no_fetch)
        if args.src is None:
            src = os.path.join(repo_dir, "tree-construction")
    if not os.path.isdir(src):
        raise SystemExit("ERROR: %s does not exist (html5lib-tests tree-construction)" % src)

    all_cases = []
    for fn in sorted(os.listdir(src)):
        if not fn.endswith(".dat"):
            continue
        for i, c in enumerate(parse_dat(os.path.join(src, fn))):
            c["id"] = "%s#%d" % (fn, i)
            all_cases.append(c)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as fh:
        json.dump({"repo": UPSTREAM_URL, "pin": PIN, "license": LICENSE,
                   "cases": all_cases}, fh)
    print("imported %d cases from %s -> %s (pin %s, license %s)" % (
        len(all_cases), src, out, PIN, LICENSE))
    return 0


if __name__ == "__main__":
    sys.exit(main())
