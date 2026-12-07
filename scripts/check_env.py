#!/usr/bin/env python3
"""RetroZilla (card 182): contributor environment preflight check.

Read-only sanity check for a fresh contributor machine. Verifies the
required Linux build tools and headers, the test runtime tools, whether
the optional external test corpora (Test262, html5lib, WPT reftests)
are fetched, and (with --win32) the Win32 MinGW cross-compile tools.

Usage:
  python3 scripts/check_env.py             # Linux build + test checks (default)
  python3 scripts/check_env.py --linux     # same as above, explicit
  python3 scripts/check_env.py --win32     # also check Win32 cross tools
  python3 scripts/check_env.py --json      # machine-readable JSON report
  python3 scripts/check_env.py --win32 --json

Exit code: 0 when every required check passes, 1 when any required
dependency is missing. Optional checks never affect the exit code.

Output legend:
  PASS      required check succeeded
  MISSING   required check failed (blocks the build; install hints printed)
  OPTIONAL  nice-to-have check; reported but never blocks

External corpora are looked up with the card 180/183 cache conventions:
  RZ_CACHE_DIR (default ${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla)
  RZ_WPT_DIR, RZ_TEST262_CASES, RZ_HTML5LIB_CASES

Python 3 standard library only. This script never writes to disk.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# WPT pin from tests/suites.json (pins.wpt), used for the OPTIONAL report.
WPT_PIN = "f779e426f86117581394b3e45e7fcbbbf9e6d795"


def cache_base():
    """Per-user RetroZilla cache dir (card 180/183 pattern)."""
    env = os.environ.get("RZ_CACHE_DIR")
    if env:
        return os.path.abspath(env)
    base = os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache")
    return os.path.join(base, "retrozilla")


def which(tool):
    return shutil.which(tool)


def pkg_config_ok(module):
    if which("pkg-config") is None:
        return False
    res = subprocess.run(["pkg-config", "--exists", module],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return res.returncode == 0


class Check(object):
    """One preflight check. kind is tool (on PATH), pkg (pkg-config module),
    path (filesystem path), or custom (callable returning a detail string or
    None when satisfied)."""

    def __init__(self, name, kind, target, required=True, hint=None, detail=None):
        self.name = name
        self.kind = kind
        self.target = target
        self.required = required
        self.hint = hint or {"debian": "", "fedora": "", "arch": ""}
        self.detail_fn = detail
        self.status = "MISSING"
        self.detail = ""

    def run(self):
        if self.kind == "tool":
            found = which(self.target)
            if found:
                self.status = "PASS"
                self.detail = found
            elif self.target == "autoconf2.13" and which("autoconf-2.13"):
                self.status = "PASS"
                self.detail = which("autoconf-2.13") + " (as autoconf-2.13)"
        elif self.kind == "pkg":
            if pkg_config_ok(self.target):
                self.status = "PASS"
                self.detail = "pkg-config module " + self.target
        elif self.kind == "path":
            if os.path.exists(self.target):
                self.status = "PASS"
                self.detail = self.target
        elif self.kind == "custom":
            note = self.detail_fn()
            if note is not None:
                self.status = "PASS"
                self.detail = note
        if self.status == "PASS" and not self.detail:
            self.detail = self.target
        return self

    @property
    def label(self):
        if self.status == "PASS":
            return "PASS"
        return "MISSING" if self.required else "OPTIONAL"


def wpt_dir():
    env = os.environ.get("RZ_WPT_DIR")
    if env:
        return os.path.abspath(env)
    return os.path.join(cache_base(), "wpt")


def check_wpt_fetched():
    """OPTIONAL: pinned WPT reftest checkout present?"""
    root = wpt_dir()
    if not os.path.isdir(root):
        return None
    marker = os.path.join(root, ".rz-wpt-pin")
    if os.path.isfile(marker):
        with open(marker, "r", encoding="utf-8", errors="replace") as fp:
            pin = fp.read().strip()
        if pin == WPT_PIN:
            return root + " (pin ok)"
        return None
    git_dir = os.path.join(root, ".git")
    if os.path.isdir(git_dir):
        res = subprocess.run(["git", "-C", root, "rev-parse", "HEAD"],
                             stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                             text=True)
        if res.returncode == 0 and res.stdout.strip() == WPT_PIN:
            return root + " (pin ok)"
    return None


def check_test262_fetched():
    """OPTIONAL: Test262 cases JSON present (RZ_TEST262_CASES, cache, /tmp)?"""
    env = os.environ.get("RZ_TEST262_CASES")
    candidates = []
    if env:
        candidates.append(os.path.abspath(env))
    candidates.append(os.path.join(cache_base(), "test262-cases.json"))
    candidates.append("/tmp/rz-test262-cases.json")
    for cand in candidates:
        if os.path.isfile(cand):
            return cand
    return None


def check_html5lib_fetched():
    """OPTIONAL: html5lib cases JSON present (RZ_HTML5LIB_CASES, cache, /tmp)?"""
    env = os.environ.get("RZ_HTML5LIB_CASES")
    candidates = []
    if env:
        candidates.append(os.path.abspath(env))
    candidates.append(os.path.join(cache_base(), "html5lib-cases.json"))
    candidates.append("/tmp/rz-html5lib-cases.json")
    for cand in candidates:
        if os.path.isfile(cand):
            return cand
    return None


def check_nsinstall():
    """Win32: nsinstall on PATH or inside MOZ_TOOLS."""
    found = which("nsinstall")
    if found:
        return found
    moz_tools = os.environ.get("MOZ_TOOLS")
    if moz_tools:
        cand = os.path.join(moz_tools, "bin", "nsinstall")
        if os.path.isfile(cand):
            return cand
        cand = os.path.join(moz_tools, "nsinstall")
        if os.path.isfile(cand):
            return cand
    return None


def linux_checks():
    checks = [
        Check("gcc", "tool", "gcc", hint={
            "debian": "sudo apt install gcc",
            "fedora": "sudo dnf install gcc",
            "arch": "sudo pacman -S gcc"}),
        Check("g++", "tool", "g++", hint={
            "debian": "sudo apt install g++",
            "fedora": "sudo dnf install gcc-c++",
            "arch": "sudo pacman -S gcc"}),
        Check("make", "tool", "make", hint={
            "debian": "sudo apt install make",
            "fedora": "sudo dnf install make",
            "arch": "sudo pacman -S make"}),
        Check("autoconf2.13", "tool", "autoconf2.13", hint={
            "debian": "sudo apt install autoconf2.13",
            "fedora": "build autoconf-2.13 from source (see docs/building.md)",
            "arch": "install autoconf2.13 from the AUR"}),
        Check("pkg-config", "tool", "pkg-config", hint={
            "debian": "sudo apt install pkg-config",
            "fedora": "sudo dnf install pkgconf-pkg-config",
            "arch": "sudo pacman -S pkgconf"}),
        Check("GTK2 dev headers", "pkg", "gtk+-2.0", hint={
            "debian": "sudo apt install libgtk2.0-dev",
            "fedora": "sudo dnf install gtk2-devel",
            "arch": "sudo pacman -S gtk2"}),
        Check("X11 dev headers", "pkg", "x11", hint={
            "debian": "sudo apt install libx11-dev",
            "fedora": "sudo dnf install libX11-devel",
            "arch": "sudo pacman -S libx11"}),
        Check("Xt dev headers", "pkg", "xt", hint={
            "debian": "sudo apt install libxt-dev",
            "fedora": "sudo dnf install libXt-devel",
            "arch": "sudo pacman -S libxt"}),
        Check("Xft dev headers", "pkg", "xft", hint={
            "debian": "sudo apt install libxft-dev",
            "fedora": "sudo dnf install libXft-devel",
            "arch": "sudo pacman -S libxft"}),
        Check("libIDL dev headers", "pkg", "libIDL-2.0", hint={
            "debian": "sudo apt install libidl-dev",
            "fedora": "sudo dnf install libIDL-devel",
            "arch": "sudo pacman -S libidl2"}),
        Check("zip", "tool", "zip", hint={
            "debian": "sudo apt install zip",
            "fedora": "sudo dnf install zip",
            "arch": "sudo pacman -S zip"}),
        Check("perl", "tool", "perl", hint={
            "debian": "sudo apt install perl",
            "fedora": "sudo dnf install perl",
            "arch": "sudo pacman -S perl"}),
        Check("ccache (optional speedup)", "tool", "ccache", required=False, hint={
            "debian": "sudo apt install ccache",
            "fedora": "sudo dnf install ccache",
            "arch": "sudo pacman -S ccache"}),
        Check("python3 (test runtime)", "tool", "python3", hint={
            "debian": "sudo apt install python3",
            "fedora": "sudo dnf install python3",
            "arch": "sudo pacman -S python"}),
        Check("xvfb-run (headless tests)", "tool", "xvfb-run", hint={
            "debian": "sudo apt install xvfb",
            "fedora": "sudo dnf install xorg-x11-server-Xvfb",
            "arch": "sudo pacman -S xorg-server-xvfb"}),
        Check("Test262 corpus fetched", "custom", "test262", required=False,
              detail=check_test262_fetched,
              hint={"debian": "python3 tools/import_test262.py",
                    "fedora": "python3 tools/import_test262.py",
                    "arch": "python3 tools/import_test262.py"}),
        Check("html5lib corpus fetched", "custom", "html5lib", required=False,
              detail=check_html5lib_fetched,
              hint={"debian": "python3 tools/import_html5lib.py",
                    "fedora": "python3 tools/import_html5lib.py",
                    "arch": "python3 tools/import_html5lib.py"}),
        Check("WPT reftest corpus fetched", "custom", "wpt", required=False,
              detail=check_wpt_fetched,
              hint={"debian": "python3 tools/import_wpt_reftests.py",
                    "fedora": "python3 tools/import_wpt_reftests.py",
                    "arch": "python3 tools/import_wpt_reftests.py"}),
    ]
    return checks


def win32_checks():
    mingw_hint = {
        "debian": "sudo apt install gcc-mingw-w64-i686 g++-mingw-w64-i686 binutils-mingw-w64-i686",
        "fedora": "sudo dnf install mingw32-gcc mingw32-gcc-c++ mingw32-binutils",
        "arch": "sudo pacman -S mingw-w64-gcc mingw-w64-binutils",
    }
    return [
        Check("i686-w64-mingw32-gcc", "tool", "i686-w64-mingw32-gcc", hint=mingw_hint),
        Check("i686-w64-mingw32-g++", "tool", "i686-w64-mingw32-g++", hint=mingw_hint),
        Check("i686-w64-mingw32-objdump", "tool", "i686-w64-mingw32-objdump", hint={
            "debian": "sudo apt install binutils-mingw-w64-i686",
            "fedora": "sudo dnf install mingw32-binutils",
            "arch": "sudo pacman -S mingw-w64-binutils"}),
        Check("i686-w64-mingw32-windres", "tool", "i686-w64-mingw32-windres", hint={
            "debian": "sudo apt install binutils-mingw-w64-i686",
            "fedora": "sudo dnf install mingw32-binutils",
            "arch": "sudo pacman -S mingw-w64-binutils"}),
        Check("nsinstall / MOZ_TOOLS", "custom", "nsinstall", detail=check_nsinstall, hint={
            "debian": "build nsinstall from tools/ or set MOZ_TOOLS to a dir containing nsinstall",
            "fedora": "build nsinstall from tools/ or set MOZ_TOOLS to a dir containing nsinstall",
            "arch": "build nsinstall from tools/ or set MOZ_TOOLS to a dir containing nsinstall"}),
    ]


def print_report(sections, as_json):
    results = []
    for title, checks in sections:
        for chk in checks:
            results.append({
                "section": title,
                "name": chk.name,
                "status": chk.label,
                "required": chk.required,
                "detail": chk.detail,
                "hint": chk.hint,
            })
    if as_json:
        missing = [r for r in results if r["status"] == "MISSING"]
        print(json.dumps({"ok": not missing, "checks": results}, indent=2))
        return not missing

    missing = []
    for title, checks in sections:
        print("== %s ==" % title)
        for chk in checks:
            print("%-8s %-32s %s" % (chk.label, chk.name, chk.detail))
            if chk.status != "PASS" and chk.required:
                missing.append(chk)
        print("")

    passed = sum(1 for _, cs in sections for c in cs if c.status == "PASS")
    total = sum(len(cs) for _, cs in sections)
    optional_missing = sum(1 for _, cs in sections for c in cs
                           if c.status != "PASS" and not c.required)
    print("SUMMARY: %d/%d checks passed, %d required missing, %d optional not present"
          % (passed, total, len(missing), optional_missing))

    if missing:
        print("")
        print("Install hints for missing required dependencies:")
        for distro, label in (("debian", "Debian/Ubuntu"), ("fedora", "Fedora"), ("arch", "Arch")):
            print("  %s:" % label)
            for chk in missing:
                hint = chk.hint.get(distro, "")
                if hint:
                    print("    %-32s %s" % (chk.name, hint))
        return False
    print("All required checks passed.")
    return True


def main():
    ap = argparse.ArgumentParser(
        description="RetroZilla contributor environment preflight (card 182)")
    ap.add_argument("--linux", action="store_true",
                    help="check Linux build + test prerequisites (default)")
    ap.add_argument("--win32", action="store_true",
                    help="also check Win32 MinGW cross-compile tools")
    ap.add_argument("--json", action="store_true",
                    help="emit a machine-readable JSON report")
    args = ap.parse_args()

    sections = [("Linux build + test prerequisites", linux_checks())]
    if args.win32:
        sections.append(("Win32 cross-compile prerequisites", win32_checks()))

    for _, checks in sections:
        for chk in checks:
            chk.run()

    ok = print_report(sections, args.json)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
