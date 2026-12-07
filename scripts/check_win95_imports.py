#!/usr/bin/env python3
"""Audit the import tables of built Win32 binaries against the Windows 95 floor
(kanban cards 094 and 187). A missing export stops a program from loading at
all, and toolchain libraries can add imports that no source scan will see.

Usage:
  python3 scripts/check_win95_imports.py [BIN_DIR]
  python3 scripts/check_win95_imports.py BIN_DIR --manifest PATH
  python3 scripts/check_win95_imports.py BIN_DIR --win95-dlls DIR

By default imports are checked against the checked-in Win95 OSR2 export
manifest (scripts/data/win95_osr2_exports.json), which checks an allowlist of
Win95 OSR2 system DLL exports plus forbidden post-Win95 DLLs (e.g. msimg32.dll,
uxtheme.dll, iphlpapi.dll). With --win95-dlls, pointing at system DLLs copied
from a real Win95 install, every import from those DLLs is checked directly
against their PE export tables.

Exit code: 0 clean, 1 offending imports found, 2 nothing could be checked.
"""

from __future__ import annotations

import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_BIN = os.path.join(REPO, "obj-win32-pentium2", "dist", "bin")
DEFAULT_MANIFEST = os.path.join(REPO, "scripts", "data", "win95_osr2_exports.json")

# Fallback known-absent list when neither --win95-dlls nor a manifest is available.
ABSENT = {
    "kernel32.dll": (
        "AddVectoredExceptionHandler GetFileAttributesExA GetFileAttributesExW "
        "GetFileSizeEx GetModuleHandleExA GetModuleHandleExW GetSystemTimes "
        "GetTickCount64 GlobalMemoryStatusEx InitializeCriticalSectionAndSpinCount "
        "InterlockedCompareExchange InterlockedExchangeAdd IsDebuggerPresent "
        "IsProcessorFeaturePresent SetDllDirectoryA SetDllDirectoryW "
        "SetFilePointerEx SetProcessDEPPolicy HeapSetInformation "
        "SignalObjectAndWait SwitchToThread TryEnterCriticalSection"
    ).split(),
    "msvcrt.dll": (
        "_aligned_malloc _fstat64 _ftime64 _gmtime64 _localtime64 _mktime64 "
        "_stat64 _strtoi64 _strtoui64 _time64 _vscprintf strcpy_s strtok_s"
    ).split(),
    "user32.dll": (
        "EnumDisplayMonitors GetMonitorInfoA GetMonitorInfoW MonitorFromPoint "
        "MonitorFromRect MonitorFromWindow SetLayeredWindowAttributes "
        "UpdateLayeredWindow"
    ).split(),
    "ws2_32.dll": (
        "freeaddrinfo getaddrinfo getnameinfo FreeAddrInfoW GetAddrInfoW"
    ).split(),
    "advapi32.dll": (
        "CreateRestrictedToken"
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


def load_manifest(path):
    """Load (exports_by_dll, forbidden_dlls) from a Win95 OSR2 JSON manifest."""
    with open(path, "r", encoding="utf-8") as fp:
        data = json.load(fp)
    raw_exports = data.get("exports", {})
    exports = {dll.lower(): set(syms) for dll, syms in raw_exports.items()}
    forbidden = set(d.lower() for d in data.get("forbidden_dlls", ()))
    return exports, forbidden


def check_import_list(imports, local_dlls, exports=None, forbidden_dlls=None):
    """Return list of offending (dll, func) pairs for a single binary's imports."""
    offending = []
    forbidden = forbidden_dlls or set()
    for dll, func in imports:
        if dll in local_dlls:
            continue
        if dll in forbidden:
            offending.append((dll, func))
            continue
        if exports is not None and dll in exports:
            missing = func not in exports[dll]
        else:
            missing = func in ABSENT.get(dll, ())
        if missing:
            offending.append((dll, func))
    return offending


def binaries(directory):
    found = []
    for sub in ("", "components"):
        for ext in ("*.exe", "*.dll"):
            found += glob.glob(os.path.join(directory, sub, ext))
    return sorted(p for p in found if os.path.isfile(p))


def audit(directory, win95_dir=None, manifest_path=None):
    """Return (exit_code, report_lines)."""
    files = binaries(directory)
    if not files:
        return 2, ["no .exe/.dll files under %s" % directory]

    exports = None
    forbidden = set()
    mode_desc = "known-absent list (incomplete; see --win95-dlls)"

    if win95_dir:
        exports = load_exports(win95_dir)
        if not exports:
            return 2, ["no export tables could be read from %s" % win95_dir]
        mode_desc = "export tables of %s" % ", ".join(sorted(exports))
    else:
        mpath = manifest_path if manifest_path is not None else DEFAULT_MANIFEST
        if mpath and os.path.isfile(mpath):
            exports, forbidden = load_manifest(mpath)
            mode_desc = "Win95 OSR2 manifest (%s: %d DLLs, %d forbidden DLLs)" % (
                os.path.relpath(mpath, REPO) if mpath.startswith(REPO) else mpath,
                len(exports),
                len(forbidden),
            )

    local = set(os.path.basename(f).lower() for f in files)
    bad, total, unread = {}, 0, []
    for path in files:
        imports = parse_imports(objdump(path))
        if not imports:
            unread.append(os.path.relpath(path, directory))
        total += len(imports)
        for dll, func in check_import_list(imports, local, exports=exports, forbidden_dlls=forbidden):
            bad.setdefault((dll, func), []).append(os.path.relpath(path, directory))

    if not total:
        return 2, ["no imports could be parsed from %d binaries" % len(files)]

    lines = ["checked %d imports in %d binaries" % (total, len(files))]
    if unread:
        lines.append("no imports parsed from: %s" % ", ".join(unread[:10]))
    lines.append("mode: %s" % mode_desc)
    for (dll, func), users in sorted(bad.items()):
        lines.append("FAIL: %s!%s imported by %d file(s): %s" % (
            dll, func, len(users), ", ".join(users[:6])))
    return (1 if bad else 0), lines


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("bin_dir", nargs="?", default=DEFAULT_BIN)
    ap.add_argument("--win95-dlls", help="directory of system DLLs from a Win95 install")
    ap.add_argument("--manifest", default=None, help="JSON Win95 export manifest (default: scripts/data/win95_osr2_exports.json)")
    args = ap.parse_args()
    code, lines = audit(args.bin_dir, args.win95_dlls, args.manifest)
    print("\n".join(lines))
    print("RESULT: %s" % {0: "OK", 1: "IMPORTS ABOVE THE WIN95 FLOOR", 2: "NOT CHECKED"}[code])
    return code


if __name__ == "__main__":
    sys.exit(main())
