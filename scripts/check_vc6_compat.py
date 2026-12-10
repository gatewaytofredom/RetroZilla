#!/usr/bin/env python3
"""Fast VC6 / C89 / C++98 portability, coupled-file, and maintainability checker.

Checks staged git diff lines by default (for .git/hooks/pre-commit), or pass
--diff-range <rev1..rev2> to audit a branch/commit range.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys

CPP_EXTS = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx")
CPP_ONLY_EXTS = (".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx")
C_ONLY_EXTS = (".c",)
EM_DASH_EXTS = (".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".py", ".md", ".yml", ".yaml")

VC6_MAX_STRING_LITERAL_BYTES = 2048
MONOLITH_LOC_THRESHOLD = 2500
MONOLITH_NET_GROWTH_WARN = 80

# Patterns checked on added code lines (after stripping strings and comments)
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

CPP_FOR_DECL_VAR = re.compile(
    r"\bfor\s*\(\s*(?:const\s+)?(?:unsigned\s+|signed\s+)?"
    r"(?:int|char|short|long|size_t|ssize_t|jsint|jsuint|PRInt\d+|PRUint\d+|PRUintn|PRIntn|uint\d+|int\d+|DWORD|UINT|ULONG)\s+"
    r"([A-Za-z_]\w*)\s*="
)

UNSPACED_NESTED_TEMPLATE = re.compile(
    r"\b[A-Za-z_]\w*\s*<\s*[A-Za-z_][\w:*&\s,]*<\s*[A-Za-z_][\w:*&\s,]*>>"
)

C99_MATH_FN = re.compile(
    r"(?<![A-Za-z0-9_.>:])\b(round|roundf|fmax|fmaxf|fmin|fminf|cbrt|cbrtf|"
    r"isnan|isinf|trunc|truncf|log2|exp2)\s*\("
)

BARE_SNPRINTF = re.compile(r"(?<![A-Za-z0-9_.>:])\bsnprintf\s*\(")

CONFLICT_MARKER = re.compile(r"^(<{7}|={7}|>{7})(\s|$)")

FORBIDDEN_VISTA_APIS = re.compile(
    r"\b(GetThreadId|GetTickCount64|InitializeConditionVariable|"
    r"SleepConditionVariableCS|WakeAllConditionVariable|WakeConditionVariable|"
    r"AcquireSRWLockExclusive|InitOnceExecuteOnce|LCMapStringEx|CompareStringEx)\s*\("
)

AD_HOC_OS_PROBE = re.compile(r"\b(GetProcAddress|GetVersionEx[AW]?)\s*\(")
OS_CAPS_ALLOWLIST_FILES = (
    "config/rz_os_caps.h",
    "gfx/src/nsRZOsCaps.cpp",
    "gfx/src/nsRZOsCaps.h",
)

SINGLE_DECLSPEC = re.compile(r"(?<!_)_declspec\s*\(")
LVALUE_CAST_ASSIGN = re.compile(r"\(\s*FARPROC\s*\)\s*[A-Za-z_]\w*\s*=")

HTML_TAG_LIST_PATH = "parser/htmlparser/public/nsHTMLTagList.h"
HTML_ELEM_TABLE_PATH = "parser/htmlparser/src/nsElementTable.cpp"
JS_MAKEFILE_PATH = "js/src/Makefile.in"
JS_MAK_PATH = "js/src/js.mak"
CSS_PROP_LIST_PATH = "layout/style/nsCSSPropList.h"
CSS_PROPS_CPP_PATH = "layout/style/nsCSSProps.cpp"
DOM_CI_ID_PATH = "dom/public/nsIDOMClassInfo.h"
DOM_CI_CPP_PATH = "dom/src/base/nsDOMClassInfo.cpp"
DOM_CI_TABLE_PATH = "dom/src/base/nsDOMClassInfoTable.h"


def strip_line_comments(line: str) -> str:
    """Strip string/char literals and comments so code regexes do not false-positive."""
    s = re.sub(r'"(?:\\.|[^"\\])*"', '""', line)
    s = re.sub(r"'(?:\\.|[^'\\])*'", "''", s)
    s = re.sub(r"/\*.*?\*/", "", s)
    idx = s.find("//")
    if idx != -1:
        s = s[:idx]
    return s


def decode_c_string_length(raw_inner: str) -> int:
    """Estimate decoded byte length of a C/C++ string literal body."""
    n = 0
    i = 0
    length = len(raw_inner)
    while i < length:
        if raw_inner[i] == "\\" and i + 1 < length:
            nxt = raw_inner[i + 1]
            if nxt == "x":
                i += 2
                while i < length and raw_inner[i] in "0123456789abcdefABCDEF":
                    i += 1
                n += 1
                continue
            if nxt in "01234567":
                i += 1
                digits = 0
                while i < length and digits < 3 and raw_inner[i] in "01234567":
                    i += 1
                    digits += 1
                n += 1
                continue
            i += 2
            n += 1
            continue
        i += 1
        n += 1
    return n


def find_oversized_string_literals(
    source: str,
    added_lines: set[int],
    limit: int = VC6_MAX_STRING_LITERAL_BYTES,
) -> list[tuple[int, int]]:
    """Find concatenated C/C++ string literals > limit bytes touching added_lines.

    Returns list of (start_lineno, byte_length).
    """
    violations: list[tuple[int, int]] = []
    n = len(source)
    i = 0
    lineno = 1

    # Track an active adjacent string literal sequence
    seq_start_line = 0
    seq_bytes = 0
    seq_touches_added = False
    in_seq = False

    def flush_seq() -> None:
        nonlocal in_seq, seq_start_line, seq_bytes, seq_touches_added
        if in_seq and seq_touches_added and seq_bytes > limit:
            violations.append((seq_start_line, seq_bytes))
        in_seq = False
        seq_start_line = 0
        seq_bytes = 0
        seq_touches_added = False

    while i < n:
        ch = source[i]
        if ch == "\n":
            lineno += 1
            i += 1
            continue
        if ch in " \t\r":
            i += 1
            continue
        # Line comment
        if ch == "/" and i + 1 < n and source[i + 1] == "/":
            end = source.find("\n", i)
            if end == -1:
                break
            i = end
            continue
        # Block comment
        if ch == "/" and i + 1 < n and source[i + 1] == "*":
            end = source.find("*/", i + 2)
            if end == -1:
                break
            lineno += source.count("\n", i, end + 2)
            i = end + 2
            continue
        # Preprocessor directive line breaks string sequence
        if ch == "#":
            flush_seq()
            end = source.find("\n", i)
            if end == -1:
                break
            i = end
            continue
        # Character literal
        if ch == "'":
            flush_seq()
            i += 1
            while i < n and source[i] != "'":
                if source[i] == "\\":
                    i += 2
                else:
                    if source[i] == "\n":
                        lineno += 1
                    i += 1
            i += 1
            continue
        # String literal (optionally prefixed with L)
        if ch == '"' or (ch == "L" and i + 1 < n and source[i + 1] == '"'):
            if ch == "L":
                i += 1
            lit_start_line = lineno
            i += 1
            buf_start = i
            while i < n and source[i] != '"':
                if source[i] == "\\":
                    if i + 1 < n and source[i + 1] == "\n":
                        lineno += 1
                    i += 2
                else:
                    if source[i] == "\n":
                        lineno += 1
                    i += 1
            raw_inner = source[buf_start:i]
            lit_end_line = lineno
            if i < n and source[i] == '"':
                i += 1
            if not in_seq:
                in_seq = True
                seq_start_line = lit_start_line
                seq_bytes = 0
                seq_touches_added = False
            seq_bytes += decode_c_string_length(raw_inner)
            if any(ln in added_lines for ln in range(lit_start_line, lit_end_line + 1)):
                seq_touches_added = True
            continue
        # Any other token terminates an adjacent string literal sequence
        flush_seq()
        i += 1

    flush_seq()
    return violations


def find_duplicate_for_vars(source: str, added_lines: set[int]) -> list[tuple[int, str]]:
    """Warn when sibling C++ `for (Type i = ...)` loops leak the same var in VC6."""
    warnings: list[tuple[int, str]] = []
    # Stack of dicts mapping var_name -> first_line declared at each brace depth
    scope_stack: list[dict[str, int]] = [{}]
    in_block_comment = False

    for lineno, raw in enumerate(source.splitlines(), start=1):
        line = raw
        if in_block_comment:
            end = line.find("*/")
            if end == -1:
                continue
            line = line[end + 2:]
            in_block_comment = False
        while True:
            start = line.find("/*")
            if start == -1:
                break
            end = line.find("*/", start + 2)
            if end == -1:
                line = line[:start]
                in_block_comment = True
                break
            line = line[:start] + line[end + 2:]

        code = strip_line_comments(line)
        m = CPP_FOR_DECL_VAR.search(code)
        if m:
            var = m.group(1)
            cur_scope = scope_stack[-1]
            if var in cur_scope:
                if lineno in added_lines or cur_scope[var] in added_lines:
                    warnings.append((lineno, var))
            else:
                cur_scope[var] = lineno

        for ch in code:
            if ch == "{":
                scope_stack.append({})
            elif ch == "}":
                if len(scope_stack) > 1:
                    scope_stack.pop()

    return warnings


def should_check_em_dash(path: str) -> bool:
    if path.startswith("kanban/") and path.endswith(".txt"):
        return True
    if path.startswith(("rzTests/", "tests/test262/", "tests/html5lib/")):
        return False
    return path.endswith(EM_DASH_EXTS)


def is_snprintf_guarded(lines: list[str], lineno: int) -> bool:
    """Return True if a nearby #ifdef _MSC_VER or _snprintf guard wraps this line."""
    lo = max(0, lineno - 12)
    hi = min(len(lines), lineno + 6)
    window = "\n".join(lines[lo:hi])
    return "_MSC_VER" in window or "_snprintf" in window


def run_git(args: list[str], cwd: str | None = None) -> str:
    return subprocess.check_output(["git", *args], text=True, errors="replace", cwd=cwd)


def read_tree_file(diff_args: list[str], path: str, cwd: str | None = None) -> str | None:
    if diff_args == ["--cached"]:
        try:
            return subprocess.check_output(
                ["git", "show", f":{path}"], text=True, errors="replace",
                stderr=subprocess.DEVNULL, cwd=cwd,
            )
        except subprocess.CalledProcessError:
            pass
    elif len(diff_args) == 1 and ".." in diff_args[0]:
        rev = diff_args[0].split("..")[-1] or "HEAD"
        try:
            return subprocess.check_output(
                ["git", "show", f"{rev}:{path}"], text=True, errors="replace",
                stderr=subprocess.DEVNULL, cwd=cwd,
            )
        except subprocess.CalledProcessError:
            pass
    full = os.path.join(cwd, path) if cwd else path
    if os.path.isfile(full):
        with open(full, "r", encoding="utf-8", errors="replace") as f:
            return f.read()
    return None


def check_html_tag_table(
    diff_args: list[str],
    touched_files: set[str],
    errors: list[str],
    cwd: str | None = None,
) -> None:
    if HTML_TAG_LIST_PATH not in touched_files and HTML_ELEM_TABLE_PATH not in touched_files:
        return
    tag_src = read_tree_file(diff_args, HTML_TAG_LIST_PATH, cwd=cwd)
    tbl_src = read_tree_file(diff_args, HTML_ELEM_TABLE_PATH, cwd=cwd)
    if tag_src is None or tbl_src is None:
        return
    tags = re.findall(r"HTML_TAG\((\w+)\s*,", tag_src)
    tbl = re.findall(r"/\*tag\*/\s*eHTMLTag_(\w+)", tbl_src)[1:]
    for i, tag in enumerate(tags):
        if i >= len(tbl):
            errors.append(
                f"{HTML_ELEM_TABLE_PATH}: gHTMLElements[] missing entry for eHTMLTag_{tag} (index {i})"
            )
            return
        if tbl[i] != tag:
            errors.append(
                f"{HTML_TAG_LIST_PATH} vs {HTML_ELEM_TABLE_PATH}: tag table mismatch at index {i} "
                f"(nsHTMLTagList={tag} vs gHTMLElements={tbl[i]})"
            )
            return


def check_js_mak_sync(
    added_code_by_file: dict[str, list[tuple[int, str]]],
    js_mak_src: str | None,
    errors: list[str],
) -> None:
    """Ensure any .c file added to js/src/Makefile.in is also listed in js/src/js.mak."""
    if JS_MAKEFILE_PATH not in added_code_by_file or js_mak_src is None:
        return
    for lineno, line in added_code_by_file[JS_MAKEFILE_PATH]:
        if line.lstrip().startswith("#"):
            continue
        for cfile in re.findall(r"\b([A-Za-z_][A-Za-z0-9_]*\.c)\b", line):
            stem = cfile[:-2]
            if cfile not in js_mak_src and f"{stem}.obj" not in js_mak_src:
                errors.append(
                    f"{JS_MAKEFILE_PATH}:{lineno}: added `{cfile}` without matching entry in {JS_MAK_PATH}"
                )


def check_css_prop_sync(
    added_code_by_file: dict[str, list[tuple[int, str]]],
    css_props_src: str | None,
    errors: list[str],
) -> None:
    """Verify shorthands and keyword tables added in nsCSSPropList.h exist in nsCSSProps.cpp."""
    if CSS_PROP_LIST_PATH not in added_code_by_file or css_props_src is None:
        return
    for lineno, line in added_code_by_file[CSS_PROP_LIST_PATH]:
        code = strip_line_comments(line)
        m_short = re.search(r"\bCSS_PROP_SHORTHAND\s*\(\s*[^,]+,\s*[^,]+,\s*(\w+)\s*\)", code)
        if m_short:
            method = m_short.group(1)
            tbl_name = f"g{method}SubpropTable"
            if tbl_name not in css_props_src:
                errors.append(
                    f"{CSS_PROP_LIST_PATH}:{lineno}: CSS_PROP_SHORTHAND `{method}` missing `{tbl_name}` in {CSS_PROPS_CPP_PATH}"
                )
        for ktable in re.findall(r"\b(k[A-Z][A-Za-z0-9_]*KTable)\b", code):
            if ktable not in css_props_src:
                errors.append(
                    f"{CSS_PROP_LIST_PATH}:{lineno}: keyword table `{ktable}` not found in {CSS_PROPS_CPP_PATH}"
                )


def check_dom_classinfo_sync(
    added_code_by_file: dict[str, list[tuple[int, str]]],
    dom_ci_id_src: str | None,
    dom_ci_cpp_src: str | None,
    dom_ci_table_src: str | None,
    errors: list[str],
) -> None:
    """Verify newly added DOMClassInfo IDs have matching NS_DEFINE_CLASSINFO_DATA entries."""
    combined = (dom_ci_cpp_src or "") + "\n" + (dom_ci_table_src or "")
    if DOM_CI_ID_PATH in added_code_by_file and combined.strip():
        for lineno, line in added_code_by_file[DOM_CI_ID_PATH]:
            code = strip_line_comments(line)
            for name in re.findall(r"\beDOMClassInfo_(\w+)_id\b", code):
                pat = re.compile(rf"\b(?:NS_DEFINE_CLASSINFO_DATA(?:_WITH_NAME)?|RZ_DOM_CI_ENTRY(?:_NAME)?)\s*\(\s*{re.escape(name)}\b")
                if not pat.search(combined):
                    errors.append(
                        f"{DOM_CI_ID_PATH}:{lineno}: `eDOMClassInfo_{name}_id` missing matching "
                        f"NS_DEFINE_CLASSINFO_DATA({name}, ...) in {DOM_CI_CPP_PATH}"
                    )
    if DOM_CI_CPP_PATH in added_code_by_file and dom_ci_id_src:
        for lineno, line in added_code_by_file[DOM_CI_CPP_PATH]:
            code = strip_line_comments(line)
            for name in re.findall(r"\bNS_DEFINE_CLASSINFO_DATA(?:_WITH_NAME)?\s*\(\s*(\w+)\s*,", code):
                if f"eDOMClassInfo_{name}_id" not in dom_ci_id_src:
                    errors.append(
                        f"{DOM_CI_CPP_PATH}:{lineno}: NS_DEFINE_CLASSINFO_DATA({name}, ...) missing "
                        f"`eDOMClassInfo_{name}_id` in {DOM_CI_ID_PATH}"
                    )


def check_diff_text(
    diff: str,
    name_status_lines: list[str],
    file_reader,
) -> tuple[list[str], list[str]]:
    """Core pure diff checker returning (errors, warnings) for unit testing and CLI."""
    errors: list[str] = []
    warnings: list[str] = []

    current_file: str | None = None
    current_line = 0
    added_lines_by_file: dict[str, set[int]] = {}
    added_code_by_file: dict[str, list[tuple[int, str]]] = {}
    deleted_count_by_file: dict[str, int] = {}

    for raw in diff.splitlines():
        if raw.startswith("+++ b/"):
            current_file = raw[6:]
            continue
        if raw.startswith("@@ "):
            m = re.search(r"\+(\d+)", raw)
            current_line = int(m.group(1)) if m else 0
            continue
        if raw.startswith("-") and not raw.startswith("---"):
            if current_file is not None:
                deleted_count_by_file[current_file] = deleted_count_by_file.get(current_file, 0) + 1
            continue
        if not raw.startswith("+") or raw.startswith("+++"):
            continue
        if current_file is None:
            continue

        line = raw[1:]
        lineno = current_line
        current_line += 1

        added_lines_by_file.setdefault(current_file, set()).add(lineno)
        added_code_by_file.setdefault(current_file, []).append((lineno, line))

        if CONFLICT_MARKER.match(line):
            errors.append(f"{current_file}:{lineno}: merge conflict marker")
            continue

        if current_file.startswith(("obj-", "dist/")) or current_file.endswith(
            (".o", ".obj", ".so", ".a", ".dll", ".exe")
        ):
            errors.append(f"{current_file}: build artifact should not be committed")
            continue

        if should_check_em_dash(current_file) and "\u2014" in line:
            errors.append(
                f"{current_file}:{lineno}: em-dash (U+2014) forbidden by repository style guide"
            )

        if current_file.endswith("Makefile.in") and ("-lX11" in line or "-lXrender" in line):
            warnings.append(
                f"{current_file}:{lineno}: X11 link flag without checking `ifdef MOZ_X11` guard: {line.strip()}"
            )

        if not current_file.endswith(CPP_EXTS):
            continue

        if line.rstrip(" \t") != line:
            warnings.append(f"{current_file}:{lineno}: trailing whitespace")

        if FORBIDDEN_HEADERS.search(line):
            errors.append(f"{current_file}:{lineno}: non-VC6 header: {line.strip()}")

        if current_file.startswith(("dom/", "content/", "layout/")) and re.search(
            r'#\s*include\s*[<"]windows\.h[>"]', line
        ):
            warnings.append(
                f"{current_file}:{lineno}: `<windows.h>` in DOM/content/layout can collide with XPCOM names (e.g. GetCurrentTime)"
            )

        code = strip_line_comments(line)
        for pat, desc in FORBIDDEN_CPP11:
            if pat.search(code):
                errors.append(f"{current_file}:{lineno}: {desc}: {line.strip()}")

        if current_file.endswith(CPP_ONLY_EXTS) and UNSPACED_NESTED_TEMPLATE.search(code):
            errors.append(
                f"{current_file}:{lineno}: C++11 unspaced `>>` in nested template (write `> >`): {line.strip()}"
            )

        m_math = C99_MATH_FN.search(code)
        if m_math and not re.match(r"^\s*#\s*define\b", code):
            errors.append(
                f"{current_file}:{lineno}: C99 math helper `{m_math.group(1)}()` breaks VC6 SP5: {line.strip()}"
            )

        if FORBIDDEN_VISTA_APIS.search(code):
            errors.append(
                f"{current_file}:{lineno}: Vista+ Win32 API breaks Win95/XP (use GetProcAddress): {line.strip()}"
            )

        if AD_HOC_OS_PROBE.search(code) and current_file not in OS_CAPS_ALLOWLIST_FILES:
            warnings.append(
                f"{current_file}:{lineno}: ad-hoc OS probe `{AD_HOC_OS_PROBE.search(code).group(1)}` "
                f"(prefer centralized config/rz_os_caps.h)"
            )

        if SINGLE_DECLSPEC.search(code):
            warnings.append(
                f"{current_file}:{lineno}: single-underscore `_declspec(...)` breaks GCC/MinGW (use `__declspec(...)`)"
            )

        if LVALUE_CAST_ASSIGN.search(code):
            errors.append(
                f"{current_file}:{lineno}: GCC-incompatible cast-as-lvalue assignment (`(FARPROC)x = ...`)"
            )

        if current_file.endswith(C_ONLY_EXTS) and C99_FOR_DECL.search(code):
            errors.append(
                f"{current_file}:{lineno}: C99 `for`-loop variable declaration in .c file (VC6/C89 requires top-of-block decl)"
            )

    added_sources: list[str] = []
    modified_files: set[str] = set()
    touched_files: set[str] = set()
    for entry in name_status_lines:
        parts = entry.split("\t")
        if len(parts) >= 2:
            status, path = parts[0], parts[-1]
            touched_files.add(path)
            if status.startswith("A") and path.endswith((".c", ".cpp")):
                added_sources.append(path)
            elif status.startswith("M"):
                modified_files.add(path)

    for src in added_sources:
        parent = src.rsplit("/", 1)[0] if "/" in src else ""
        mk = f"{parent}/Makefile.in" if parent else "Makefile.in"
        grandparent = parent.rsplit("/", 1)[0] if "/" in parent else ""
        gp_mk = f"{grandparent}/Makefile.in" if grandparent else ""
        if mk not in touched_files and not (
            parent.endswith("/shims") and gp_mk in touched_files
        ):
            warnings.append(f"{src}: newly added source file without matching {mk} update")

    # Whole-file checks on touched C/C++ files (VC6 string literal limit, snprintf guard,
    # VC6 sibling for-loop var scoping, monolith growth warning)
    for path, added_lines in added_lines_by_file.items():
        if not path.endswith(CPP_EXTS):
            continue
        source = file_reader(path)
        if source is None:
            continue
        src_lines = source.splitlines()

        for start_line, nbytes in find_oversized_string_literals(source, added_lines):
            errors.append(
                f"{path}:{start_line}: string literal is {nbytes} bytes (> VC6 SP5 {VC6_MAX_STRING_LITERAL_BYTES}-byte C2026 limit; split into chunks)"
            )

        for lineno, line in added_code_by_file.get(path, []):
            code = strip_line_comments(line)
            if BARE_SNPRINTF.search(code) and not re.match(r"^\s*#\s*define\b", code):
                if not is_snprintf_guarded(src_lines, lineno):
                    errors.append(
                        f"{path}:{lineno}: unguarded `snprintf()` breaks VC6 SP5 (use PR_snprintf or guard with #ifdef _MSC_VER _snprintf)"
                    )

        if path.endswith(CPP_ONLY_EXTS):
            for lineno, var in find_duplicate_for_vars(source, added_lines):
                warnings.append(
                    f"{path}:{lineno}: sibling `for (... {var} = ...)` in same scope breaks VC6 scoping quirk (declare `{var}` once or rename)"
                )

        if path in modified_files:
            net_added = len(added_lines) - deleted_count_by_file.get(path, 0)
            pre_loc = len(src_lines) - net_added
            if pre_loc > MONOLITH_LOC_THRESHOLD and net_added > MONOLITH_NET_GROWTH_WARN:
                warnings.append(
                    f"{path}: monolith growth (+{net_added} net lines added to {pre_loc}-LOC file > {MONOLITH_LOC_THRESHOLD} LOC; consider extracting a 200-600 LOC seam TU)"
                )

    # Coupled-file synchronization checks
    check_js_mak_sync(added_code_by_file, file_reader(JS_MAK_PATH), errors)
    check_css_prop_sync(added_code_by_file, file_reader(CSS_PROPS_CPP_PATH), errors)
    check_dom_classinfo_sync(
        added_code_by_file,
        file_reader(DOM_CI_ID_PATH),
        file_reader(DOM_CI_CPP_PATH),
        file_reader(DOM_CI_TABLE_PATH),
        errors,
    )

    return errors, warnings


def check_diff(diff_args: list[str], cwd: str | None = None) -> int:
    diff = run_git(["diff", "-U0", "--no-color", *diff_args], cwd=cwd)
    name_status = run_git(["diff", "--name-status", *diff_args], cwd=cwd).splitlines()

    def reader(path: str) -> str | None:
        return read_tree_file(diff_args, path, cwd=cwd)

    errors, warnings = check_diff_text(diff, name_status, reader)

    touched_files = {
        entry.split("\t")[-1]
        for entry in name_status
        if len(entry.split("\t")) >= 2
    }
    check_html_tag_table(diff_args, touched_files, errors, cwd=cwd)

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
