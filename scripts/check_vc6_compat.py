#!/usr/bin/env python3
"""Fast VC6 / C89 / C++98 portability & hygiene checker for RetroZilla.

Checks staged git diff lines by default (for .git/hooks/pre-commit), or pass
--diff-range <rev1..rev2> to audit a branch/commit range.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys

CPP_EXTS = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx")
C_ONLY_EXTS = (".c",)

# Patterns checked on added code lines (after stripping // and /* ... */ comments on the line)
FORBIDDEN_CPP11 = [
    (re.compile(r"\bnullptr\b"), "C++11 `nullptr` (use `nsnull` or `NULL`)"),
    (re.compile(r"\benum\s+(class|struct)\b"), "C++11 `enum class/struct`"),
    (re.compile(r"\b(constexpr|static_assert|decltype|thread_local|noexcept)\b"), "C++11 keyword"),
    (re.compile(r"\)\s*(?:const\s*)?(?:override|final)\s*(?:;|=|\{|$)"), "C++11 `override`/`final`"),
    (re.compile(r"\bfor\s*\([^;:{]*\s+:\s+[^:]"), "C++11 range-based `for`"),
    (re.compile(r"(?:^|[{;(\s])auto\s+(?:const\s+)?[&*]?\s*[A-Za-z_]\w*\s*="), "C++11 `auto` type deduction"),
]

FORBIDDEN_HEADERS = re.compile(
    r"#\s*include\s*<(stdint\.h|stdbool\.h|cstdint|unordered_map|unordered_set|"
    r"thread|mutex|atomic|tuple|array|optional|variant|string_view|regex|chrono)>"
)

C99_FOR_DECL = re.compile(
    r"\bfor\s*\(\s*(?:const\s+)?(?:unsigned\s+|signed\s+)?"
    r"(?:int|char|short|long|size_t|ssize_t|jsint|jsuint|PRInt\d+|PRUint\d+)\s+[A-Za-z_]"
)

CONFLICT_MARKER = re.compile(r"^(<{7}|={7}|>{7})(\s|$)")


def strip_line_comments(line: str) -> str:
    # Strip string literals first so patterns inside strings don't false-positive.
    s = re.sub(r'"(?:\\.|[^"\\])*"', '""', line)
    s = re.sub(r"'(?:\\.|[^'\\])*'", "''", s)
    s = re.sub(r"/\*.*?\*/", "", s)
    idx = s.find("//")
    if idx != -1:
        s = s[:idx]
    return s


def run_git(args: list[str]) -> str:
    return subprocess.check_output(["git", *args], text=True, errors="replace")


def check_diff(diff_args: list[str]) -> int:
    diff = run_git(["diff", "-U0", "--no-color", *diff_args])
    errors: list[str] = []
    warnings: list[str] = []

    current_file: str | None = None
    current_line = 0

    for raw in diff.splitlines():
        if raw.startswith("+++ b/"):
            current_file = raw[6:]
            continue
        if raw.startswith("@@ "):
            m = re.search(r"\+(\d+)", raw)
            current_line = int(m.group(1)) if m else 0
            continue
        if not raw.startswith("+") or raw.startswith("+++"):
            continue
        if current_file is None:
            continue

        line = raw[1:]
        lineno = current_line
        current_line += 1

        if CONFLICT_MARKER.match(line):
            errors.append(f"{current_file}:{lineno}: merge conflict marker")
            continue

        if current_file.startswith(("obj-", "dist/")) or current_file.endswith((".o", ".obj", ".so", ".a", ".dll", ".exe")):
            errors.append(f"{current_file}: build artifact should not be committed")
            continue

        if not current_file.endswith(CPP_EXTS):
            continue

        if line.rstrip(" \t") != line:
            warnings.append(f"{current_file}:{lineno}: trailing whitespace")

        if FORBIDDEN_HEADERS.search(line):
            errors.append(f"{current_file}:{lineno}: non-VC6 header: {line.strip()}")

        code = strip_line_comments(line)
        for pat, desc in FORBIDDEN_CPP11:
            if pat.search(code):
                errors.append(f"{current_file}:{lineno}: {desc}: {line.strip()}")

        if current_file.endswith(C_ONLY_EXTS) and C99_FOR_DECL.search(code):
            errors.append(f"{current_file}:{lineno}: C99 `for`-loop variable declaration in .c file (VC6/C89 requires top-of-block decl)")

    # Check newly added .c/.cpp files have a Makefile.in update in the same commit
    name_status = run_git(["diff", "--name-status", *diff_args]).splitlines()
    added_sources = []
    touched_files = set()
    for entry in name_status:
        parts = entry.split("\t")
        if len(parts) >= 2:
            status, path = parts[0], parts[-1]
            touched_files.add(path)
            if status.startswith("A") and path.endswith((".c", ".cpp")):
                added_sources.append(path)

    for src in added_sources:
        parent = src.rsplit("/", 1)[0] if "/" in src else ""
        mk = f"{parent}/Makefile.in" if parent else "Makefile.in"
        if mk not in touched_files:
            warnings.append(f"{src}: newly added source file without matching {mk} update")

    for w in warnings:
        print(f"WARN:  {w}", file=sys.stderr)
    for e in errors:
        print(f"ERROR: {e}", file=sys.stderr)

    if errors:
        print(f"\nVC6/C++98 check failed with {len(errors)} error(s).", file=sys.stderr)
        return 1
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Check RetroZilla diff for VC6/C89/C++98 portability.")
    ap.add_argument("--diff-range", help="Git revision range (e.g. master..HEAD); defaults to --cached.")
    args = ap.parse_args()
    diff_args = [args.diff_range] if args.diff_range else ["--cached"]
    return check_diff(diff_args)


if __name__ == "__main__":
    raise SystemExit(main())
