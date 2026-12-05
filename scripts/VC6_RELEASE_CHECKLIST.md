# RetroZilla VC6 SP5 Release Verification Checklist (card 066)

Run before every Win95/98/NT4/2000 release build. All items must pass.

## Automated (run on Linux CI host)

- [ ] `python3 scripts/package_win95_release.py` exits 0
  - verifies `js/src/Makefile.in` ↔ `js/src/js.mak` source parity
  - runs `scripts/check_vc6_compat.py --diff-range master..HEAD` (0 errors)
  - scans `widget/ xpcom/ gfx/ js/src/ security/ netwerk/` for Win32 APIs
    missing from the Win95/NT4 floor (e.g. `InitializeCriticalSectionEx`,
    `BCryptGenRandom`, `RtlGenRandom`, `GetTickCount64`)
- [ ] `python3 scripts/run_modern_tests.py` exits 0 (BASELINE OK)
- [ ] `MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build` exits 0

## VC6 SP5 build (Windows host)

- [ ] Set up VC6 SP5, the Processor Pack and MozillaBuild as in `readme.md`,
      copy `mozconfig-suite.txt` to `mozconfig`, then from the
      `start-msvc6.bat` shell `make -f client.mk configure build` succeeds with
      zero errors (`client.mak` is a stub that only prints a URL)
- [ ] No C++11 constructs (checked by pre-commit hook `check_vc6_compat.py`):
      no `auto`/`nullptr`/range-`for`/lambdas/`override`/`final`/`enum class`,
      nested `>>` written as `> >`, no `stdint.h`/`stdbool.h` includes
- [ ] Strict C89 in `.c` files: all locals at top of block, `/* */` comments,
      SpiderMonkey/NSPR types only (`JSBool`, `jsval`, `PRInt32`, ...)
- [ ] VC6 for-loop scoping: never two sibling `for (PRInt32 i = 0; ...)` in
      one block

## Win32 binaries

- [ ] `python3 scripts/check_win95_imports.py <objdir>/dist/bin` reports OK
- [ ] Preferably repeat with `--win95-dlls <dir of DLLs from a Win95 install>`;
      the built-in list of absent functions is not complete

## Win95 runtime smoke

- [ ] RetroZilla starts on Windows 95 OSR2 and NT 4.0 SP6
- [ ] `rzTests/rz3-test.htm` … `rzTests/rz-js-es6-stdlib.js` pages load
      without crashing
- [ ] `window.crypto.getRandomValues` returns non-constant bytes (uses NSS
      PK11_GenerateRandom, not XP+ RtlGenRandom)
- [ ] No dependency on Winsock 2-only or XP+ shell APIs

## Packaging

- [ ] `python3 scripts/package_win95_release.py --write` produces
      `dist/win95-release-manifest.txt` with sha256 for each binary
- [ ] Archive layout: `retrozilla.exe`, `libmozjs.dll`, `xul.dll`,
      `xpcom.dll`, `components/`, `chrome/`, `defaults/` at root
