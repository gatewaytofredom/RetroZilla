#!/usr/bin/env python3
"""RetroZilla (card 114): clone/use pinned tc39/test262 outside the source tree
and export a deterministic, curated subset of JS conformance tests covering
RetroZilla's implemented ES5/ES6/ES2020 features to /tmp/rz-test262-cases.json.

Upstream pin (fetched OUTSIDE the source tree, one-time network fetch):
  repo:       https://github.com/tc39/test262.git
  commit:     b0f0d0972a66d8d35665c16edba725889faef15b
  license:    BSD-3-Clause (see LICENSE in the fetched tree)
  local copy: /tmp/rz-test262

Usage:
  python3 tools/import_test262.py [--repo-dir /tmp/rz-test262] [--out /tmp/rz-test262-cases.json]
"""

import argparse
import json
import os
import re
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPSTREAM_URL = "https://github.com/tc39/test262.git"
PIN = "b0f0d0972a66d8d35665c16edba725889faef15b"
LICENSE = "BSD-3-Clause"
DEFAULT_REPO_DIR = "/tmp/rz-test262"
DEFAULT_OUT = "/tmp/rz-test262-cases.json"

FM_RE = re.compile(r"/\*---\s*\n(.*?)\n---\*/", re.S)

# Allowlist of Test262 feature flags corresponding to features implemented in
# RetroZilla. Any test declaring a feature outside this set (e.g. BigInt,
# Proxy, Reflect, SharedArrayBuffer, Atomics, Temporal, decorators,
# class-fields-private, regexp-lookbehind, etc.) is excluded.
ALLOWED_FEATURES = frozenset([
    "arrow-function",
    "let",
    "const",
    "template",
    "destructuring-assignment",
    "destructuring-binding",
    "default-parameters",
    "rest-parameters",
    "object-rest",
    "object-spread",
    "computed-property-names",
    "class",
    "super",
    "Promise",
    "Promise.prototype.finally",
    "Promise.allSettled",
    "Promise.any",
    "async-functions",
    "optional-chaining",
    "coalesce-expression",
    "Map",
    "Set",
    "Symbol",
    "Symbol.iterator",
    "Symbol.toStringTag",
    "Symbol.toPrimitive",
    "Symbol.hasInstance",
    "Symbol.prototype.description",
    "for-of",
    "Object.is",
    "Object.fromEntries",
    "Object.hasOwn",
    "WeakMap",
    "WeakSet",
    "generators",
    "Array.prototype.includes",
    "Array.prototype.flat",
    "Array.prototype.flatMap",
    "String.prototype.includes",
    "String.prototype.endsWith",
    "String.prototype.trimStart",
    "String.prototype.trimEnd",
    "globalThis",
])

# Harness files verified to parse and execute cleanly in RetroZilla xpcshell
# (excludes harness helpers relying on Function.prototype.bind, TypedArray,
# Proxy, Intl, Temporal, or $262 host hooks).
ALLOWED_INCLUDES = frozenset([
    "assert.js",
    "sta.js",
    "doneprintHandle.js",
    "compareArray.js",
    "compareIterator.js",
    "deepEqual.js",
    "fnGlobalObject.js",
    "isConstructor.js",
    "nans.js",
    "nativeErrors.js",
    "promiseHelper.js",
    "tcoHelper.js",
    "asyncHelpers.js",
    "decimalToHexString.js",
    "dateConstants.js",
])

DISALLOWED_FLAGS = frozenset([
    "module",
    "generated",
    "CanBlockIsFalse",
    "CanBlockIsTrue",
    "non-deterministic",
])

# Curated buckets: (category, list of subdirs under test/, max_count, filename_filter_or_None)
# Even stride sampling across lexicographically sorted eligible paths keeps
# the subset deterministic, representative across sub-features, and fast (~350 tests).
BUCKETS = [
    ("arrow-function", ["language/expressions/arrow-function"], 24, None),
    ("let", ["language/statements/let"], 14, None),
    ("const", ["language/statements/const"], 14, None),
    ("template-literal", ["language/expressions/template-literal"], 18, None),
    ("destructuring", [
        "language/destructuring",
        "language/expressions/assignment/destructuring",
    ], 20, None),
    ("spread-rest", [
        "language/expressions/array",
        "language/expressions/call",
        "language/rest-parameters",
    ], 20, "spread-or-rest"),
    ("class", [
        "language/statements/class",
        "language/expressions/class",
    ], 24, None),
    ("promise", ["built-ins/Promise"], 28, None),
    ("async-await", [
        "language/statements/async-function",
        "language/expressions/async-arrow-function",
        "language/expressions/await",
    ], 22, None),
    ("json", ["built-ins/JSON"], 24, None),
    ("object-defineProperty", ["built-ins/Object/defineProperty"], 16, None),
    ("object-create", ["built-ins/Object/create"], 14, None),
    ("object-getPrototypeOf", ["built-ins/Object/getPrototypeOf"], 10, None),
    ("object-keys", ["built-ins/Object/keys"], 10, None),
    ("object-values", ["built-ins/Object/values"], 10, None),
    ("object-entries", ["built-ins/Object/entries"], 10, None),
    ("object-assign", ["built-ins/Object/assign"], 12, None),
    ("object-freeze", ["built-ins/Object/freeze"], 12, None),
    ("optional-chaining", ["language/expressions/optional-chaining"], 18, None),
    ("nullish-coalescing", ["language/expressions/coalesce"], 16, None),
    ("map", ["built-ins/Map"], 18, None),
    ("set", ["built-ins/Set"], 18, None),
    ("symbol", ["built-ins/Symbol"], 16, None),
    ("for-of", ["language/statements/for-of"], 16, None),
]


def _strip_comment(val):
    in_s = False
    in_d = False
    for idx, ch in enumerate(val):
        if ch == "'" and not in_d:
            in_s = not in_s
        elif ch == '"' and not in_s:
            in_d = not in_d
        elif ch == "#" and not in_s and not in_d:
            return val[:idx].strip()
    return val.strip()


def _parse_inline_list(val):
    val = _strip_comment(val)
    if val.startswith("[") and val.endswith("]"):
        inner = val[1:-1].strip()
        if not inner:
            return []
        return [item.strip().strip("\"'") for item in inner.split(",") if item.strip()]
    if val:
        return [val.strip("\"'")]
    return []


def parse_frontmatter(source):
    """Parse Test262 YAML frontmatter using stdlib only."""
    m = FM_RE.search(source)
    meta = {
        "features": [],
        "flags": [],
        "includes": [],
        "negative": None,
    }
    if not m:
        return meta
    lines = m.group(1).splitlines()
    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            i += 1
            continue
        if not line[0].isspace() and ":" in line:
            key, val = line.split(":", 1)
            key = key.strip()
            val = val.strip()
            if key in ("features", "flags", "includes"):
                if val:
                    meta[key] = _parse_inline_list(val)
                    i += 1
                else:
                    items = []
                    i += 1
                    while i < len(lines):
                        cur = lines[i]
                        s = cur.strip()
                        if not s or s.startswith("#"):
                            i += 1
                            continue
                        if not cur[0].isspace():
                            break
                        if s.startswith("- "):
                            item = _strip_comment(s[2:]).strip("\"'")
                            if item:
                                items.append(item)
                        i += 1
                    meta[key] = items
            elif key == "negative":
                neg = {}
                i += 1
                while i < len(lines):
                    cur = lines[i]
                    s = cur.strip()
                    if not s or s.startswith("#"):
                        i += 1
                        continue
                    if not cur[0].isspace():
                        break
                    if ":" in s:
                        nk, nv = s.split(":", 1)
                        neg[nk.strip()] = _strip_comment(nv).strip("\"'")
                    i += 1
                meta["negative"] = neg if neg else None
            else:
                i += 1
        else:
            i += 1
    return meta


def ensure_repo(repo_dir, pin, allow_fetch):
    """Ensure tc39/test262 is cloned outside the RetroZilla source tree."""
    abs_repo = os.path.abspath(repo_dir)
    abs_root = os.path.abspath(REPO_ROOT)
    if abs_repo == abs_root or abs_repo.startswith(abs_root + os.sep):
        raise SystemExit(
            "ERROR: Test262 checkout MUST live outside the RetroZilla source tree "
            "(got %s inside %s)" % (abs_repo, abs_root)
        )

    git_dir = os.path.join(abs_repo, ".git")
    if not os.path.isdir(git_dir):
        if not allow_fetch:
            raise SystemExit(
                "ERROR: %s does not exist and --no-fetch was set" % abs_repo
            )
        os.makedirs(abs_repo, exist_ok=True)
        print("Fetching tc39/test262 pin %s into %s ..." % (pin, abs_repo), flush=True)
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
            # Fallback to shallow clone of default branch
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


def sample_deterministic(items, limit):
    """Pick up to `limit` items evenly spread across sorted `items`."""
    n = len(items)
    if n <= limit:
        return list(items)
    if limit <= 0:
        return []
    if limit == 1:
        return [items[0]]
    chosen = []
    used = set()
    for k in range(limit):
        idx = int(round(k * (n - 1) / float(limit - 1)))
        while idx in used and idx + 1 < n:
            idx += 1
        used.add(idx)
        chosen.append(items[idx])
    return chosen


def collect_bucket(test_root, subdirs, limit, fn_filter):
    candidates = []
    for rel_sub in subdirs:
        sub_path = os.path.join(test_root, rel_sub)
        if not os.path.isdir(sub_path):
            continue
        for root, dirs, files in os.walk(sub_path):
            dirs.sort()
            for fn in sorted(files):
                if not fn.endswith(".js") or "_FIXTURE" in fn:
                    continue
                if fn_filter == "spread-or-rest":
                    if rel_sub in ("language/expressions/array", "language/expressions/call"):
                        if "spread" not in fn:
                            continue
                full = os.path.join(root, fn)
                rel = os.path.relpath(full, test_root).replace(os.sep, "/")
                with open(full, encoding="utf-8", errors="replace") as fh:
                    src = fh.read()
                if "$262" in src:
                    continue
                meta = parse_frontmatter(src)
                if any(ft not in ALLOWED_FEATURES for ft in meta["features"]):
                    continue
                if any(fl in DISALLOWED_FLAGS for fl in meta["flags"]):
                    continue
                if any(inc not in ALLOWED_INCLUDES for inc in meta["includes"]):
                    continue
                candidates.append((rel, meta, src))
    candidates.sort(key=lambda item: item[0])
    return sample_deterministic(candidates, limit)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--repo-dir", default=DEFAULT_REPO_DIR,
                    help="path to tc39/test262 checkout outside source tree")
    ap.add_argument("--out", default=DEFAULT_OUT,
                    help="output JSON cases path")
    ap.add_argument("--pin", default=PIN, help="expected upstream commit SHA")
    ap.add_argument("--no-fetch", action="store_true",
                    help="fail instead of cloning if repo-dir is missing")
    args = ap.parse_args()

    head = ensure_repo(args.repo_dir, args.pin, allow_fetch=not args.no_fetch)
    test_root = os.path.join(args.repo_dir, "test")
    harness_root = os.path.join(args.repo_dir, "harness")

    cases = []
    seen_ids = set()
    needed_harness = {"sta.js", "assert.js", "doneprintHandle.js"}
    cat_counts = {}

    for category, subdirs, limit, fn_filter in BUCKETS:
        picked = collect_bucket(test_root, subdirs, limit, fn_filter)
        added = 0
        for rel, meta, src in picked:
            if rel in seen_ids:
                continue
            seen_ids.add(rel)
            for inc in meta["includes"]:
                needed_harness.add(inc)
            cases.append({
                "id": rel,
                "category": category,
                "flags": meta["flags"],
                "includes": meta["includes"],
                "negative": meta["negative"],
                "features": meta["features"],
                "source": src,
            })
            added += 1
        cat_counts[category] = added

    cases.sort(key=lambda c: c["id"])

    harness = {}
    for hname in sorted(needed_harness):
        hpath = os.path.join(harness_root, hname)
        with open(hpath, encoding="utf-8", errors="replace") as fh:
            harness[hname] = fh.read()

    payload = {
        "repo": UPSTREAM_URL,
        "pin": head,
        "license": LICENSE,
        "harness": harness,
        "cases": cases,
    }
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as fh:
        json.dump(payload, fh)

    print("imported %d Test262 cases -> %s (pin %s, license %s)" % (
        len(cases), args.out, head, LICENSE
    ))
    for cat in sorted(cat_counts):
        print("  %-24s %3d" % (cat, cat_counts[cat]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
