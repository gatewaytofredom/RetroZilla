#!/usr/bin/env python3
"""Audit the import tables of built Win32 binaries against the Windows 95 floor
(kanban card 094). A missing export stops a program from loading at all, and
toolchain libraries can add imports that no source scan will see.

Usage:
  python3 scripts/check_win95_imports.py [BIN_DIR]
  python3 scripts/check_win95_imports.py BIN_DIR --win95-dlls DIR

By default imports are compared with a list of functions known to be absent from
Windows 95. That list is NOT complete. With --win95-dlls, pointing at system
DLLs copied from a real Win95 install, every import from those DLLs is checked
against their export tables, which is the authoritative test.

Exit code: 0 clean, 1 offending imports found, 2 nothing could be checked.
"""

from __future__ import annotations

import argparse
import glob
import os
import re
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BIN = os.path.join(REPO, "obj-win32-pentium2", "dist", "bin")

ABSENT = {
    "kernel32.dll": (
        "AddVectoredExceptionHandler GetFileAttributesExA GetFileAttributesExW "
        "GetFileSizeEx GetModuleHandleExA GetModuleHandleExW GetSystemTimes "
        "GetTickCount64 GlobalMemoryStatusEx InitializeCriticalSectionAndSpinCount "
        "InterlockedCompareExchange InterlockedExchangeAdd IsDebuggerPresent "
        "SetFilePointerEx SignalObjectAndWait SwitchToThread TryEnterCriticalSection"
    ).split(),
    "msvcrt.dll": (
        "_aligned_malloc _fstat64 _ftime64 _gmtime64 _localtime64 _mktime64 "
        "_stat64 _strtoi64 _strtoui64 _time64 _vscprintf strcpy_s strtok_s"
    ).split(),
}

DLL_LINE = re.compile(r"^\s*DLL Name:\s*(\S+)")
IMPORT_LINE = re.compile(r"^\s+[0-9a-f]+\s+(?:<none>\s+)?[0-9a-f]+\s+([A-Za-z_?@][^\s]*)")
EXPORT_LINE = re.compile(r"^\s*\[\s*\d+\]\s+(?:\+base\[\s*\d+\]\s+)?(?:[0-9a-f]{4}\s+)?([A-Za-z_?@]\S*)$")


def objdump(path):
    tool = shutil.which("i686-w64-mingw32-objdump") or shutil.which("objdump")
    if not tool:
        raise RuntimeError("objdump not found")
    p = subprocess.run([tool, "-p", path], stdout=subprocess.PIPE,
                       stderr=subprocess.DEVNULL)
    return p.stdout.decode("utf-8", "replace") if p.returncode == 0 else ""


def parse_imports(text):
    """Return [(dll_lowercase, function)] from `objdump -p` output."""
    found, dll = [], None
    for line in text.splitlines():
        m = DLL_LINE.match(line)
        if m:
            dll = m.group(1).lower()
        elif not line.strip():
            dll = None
        elif dll:
            m = IMPORT_LINE.match(line)
            if m:
                found.append((dll, m.group(1)))
    return found


def parse_exports(text):
    names, inside = set(), False
    for line in text.splitlines():
        if "[Ordinal/Name Pointer] Table" in line:
            inside = True
        elif inside:
            m = EXPORT_LINE.match(line)
            if m:
                names.add(m.group(1))
            elif not line.strip():
                inside = False
    return names


def load_exports(directory):
    table = {}
    for fn in os.listdir(directory):
        if fn.lower().endswith(".dll"):
            names = parse_exports(objdump(os.path.join(directory, fn)))
            if names:
                table[fn.lower()] = names
    return table


def binaries(directory):
    found = []
    for sub in ("", "components"):
        for ext in ("*.exe", "*.dll"):
            found += glob.glob(os.path.join(directory, sub, ext))
    return sorted(p for p in found if os.path.isfile(p))


def audit(directory, win95_dir=None):
    """Return (exit_code, report_lines)."""
    files = binaries(directory)
    if not files:
        return 2, ["no .exe/.dll files under %s" % directory]
    exports = load_exports(win95_dir) if win95_dir else None
    if win95_dir and not exports:
        return 2, ["no export tables could be read from %s" % win95_dir]
    local = set(os.path.basename(f).lower() for f in files)
    bad, total, unread = {}, 0, []
    for path in files:
        imports = parse_imports(objdump(path))
        if not imports:
            unread.append(os.path.relpath(path, directory))
        total += len(imports)
        for dll, func in imports:
            if dll in local:
                continue
            if exports is not None and dll in exports:
                missing = func not in exports[dll]
            else:
                missing = func in ABSENT.get(dll, ())
            if missing:
                bad.setdefault((dll, func), []).append(os.path.relpath(path, directory))
    if not total:
        return 2, ["no imports could be parsed from %d binaries" % len(files)]
    lines = ["checked %d imports in %d binaries" % (total, len(files))]
    if unread:
        lines.append("no imports parsed from: %s" % ", ".join(unread[:10]))
    if exports is None:
        lines.append("mode: known-absent list (incomplete; see --win95-dlls)")
    else:
        lines.append("mode: export tables of %s" % ", ".join(sorted(exports)))
    for (dll, func), users in sorted(bad.items()):
        lines.append("FAIL: %s!%s imported by %d file(s): %s" % (
            dll, func, len(users), ", ".join(users[:6])))
    return (1 if bad else 0), lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bin_dir", nargs="?", default=DEFAULT_BIN)
    ap.add_argument("--win95-dlls", help="directory of system DLLs from a Win95 install")
    args = ap.parse_args()
    code, lines = audit(args.bin_dir, args.win95_dlls)
    print("\n".join(lines))
    print("RESULT: %s" % {0: "OK", 1: "IMPORTS ABOVE THE WIN95 FLOOR", 2: "NOT CHECKED"}[code])
    return code


if __name__ == "__main__":
    sys.exit(main())
