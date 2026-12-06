#!/usr/bin/env python3
"""RetroZilla (card 113): parse html5lib-tests tree-construction .dat files
into a JSON case file consumed by scripts/run_html_tests.py.

Upstream pin (fetched OUTSIDE the source tree, one-time network fetch):
  repo:   https://github.com/html5lib/html5lib-tests.git
  commit: 9329e64694e7835d0dcff9811e22856ef6ad16f9
          (last commit still carrying tree-construction/ before it moved
          to WPT; 2026-06-20)
  license: MIT (see LICENSE in the fetched tree)
  local copy: /tmp/rz-html5lib/html5lib-tests

Usage:
  python3 tools/import_html5lib.py [SRC_DIR] [OUT.json]
"""
import json
import os
import sys

DEFAULT_SRC = "/tmp/rz-html5lib/html5lib-tests/tree-construction"
PIN = "9329e64694e7835d0dcff9811e22856ef6ad16f9"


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
    src = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_SRC
    out = sys.argv[2] if len(sys.argv) > 2 else "/tmp/rz-html5lib-cases.json"
    all_cases = []
    for fn in sorted(os.listdir(src)):
        if not fn.endswith(".dat"):
            continue
        for i, c in enumerate(parse_dat(os.path.join(src, fn))):
            c["id"] = "%s#%d" % (fn, i)
            all_cases.append(c)
    with open(out, "w") as fh:
        json.dump({"pin": PIN, "cases": all_cases}, fh)
    print("imported %d cases from %s -> %s (pin %s)" % (len(all_cases), src, out, PIN))


if __name__ == "__main__":
    main()
