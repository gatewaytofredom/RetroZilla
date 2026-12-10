# RetroZilla Contributor Build & Test Guide

This guide gives a new contributor a zero-guesswork path to build and test
RetroZilla on a fresh machine. It covers the Linux GCC build, the Win32
Pentium II / Windows 95 MinGW cross-build, pointers for the native Visual
C++ 6.0 SP5 build, the verification gate, and the optional external test
suites. The portability contract (VC6 SP5, C89, C++98, zero SSE on Win95
targets) is documented in `AGENTS.md` and enforced by
`scripts/check_vc6_compat.py`; read it before touching C/C++ code.

## 0. Preflight: check your environment first

Run the environment preflight script before installing anything by hand:

```bash
python3 scripts/check_env.py             # Linux build + test prerequisites
python3 scripts/check_env.py --win32     # also check Win32 cross tools
python3 scripts/check_env.py --json      # machine-readable report
```

`scripts/check_env.py` is read-only, uses only the Python 3 standard
library, prints one `PASS` / `MISSING` / `OPTIONAL` line per check with
concrete Debian/Ubuntu, Fedora, and Arch install hints, and exits 0 when
all required checks pass (1 when required dependencies are missing).

### Required Linux build tools and headers

- `gcc`, `g++`, `make`, `perl`, `zip`, `pkg-config`
- `autoconf2.13` (also accepted as `autoconf-2.13`); the mozconfigs set
  `AUTOCONF=autoconf2.13`, so the modern autoconf 2.69+ is not a substitute
- Dev headers resolvable via pkg-config: `gtk+-2.0`, `x11`, `xt`, `xft`,
  `libIDL-2.0`
- Optional but recommended: `ccache` (the Linux mozconfig picks it up
  automatically and sets `CCACHE_BASEDIR`/`CCACHE_NOHASHDIR`)

Typical install commands:

```bash
# Debian/Ubuntu
sudo apt install gcc g++ make autoconf2.13 pkg-config perl zip \
    libgtk2.0-dev libx11-dev libxt-dev libxft-dev libidl-dev \
    ccache python3 xvfb

# Fedora
sudo dnf install gcc gcc-c++ make perl zip pkgconf-pkg-config \
    gtk2-devel libX11-devel libXt-devel libXft-devel libIDL-devel \
    ccache python3 xorg-x11-server-Xvfb

# Arch
sudo pacman -S gcc make perl zip pkgconf gtk2 libx11 libxt libxft \
    libidl2 ccache python xorg-server-xvfb
# Arch note: autoconf2.13 is available from the AUR.
```

### Test runtime tools

- `python3` (all scripts are Python 3 stdlib only)
- `xvfb-run` (headless browser tests under X11)

## 1. Linux GCC build (development and testing)

The Linux mozconfig is `mozconfig-linux.txt` at the repo root. It targets
GCC 13+, builds the suite (`--enable-application=suite`) into
`obj-linux-release/`, uses `autoconf2.13`, and auto-enables ccache when
present.

```bash
cd <retrozilla checkout>
python3 scripts/check_env.py                       # confirm prerequisites
MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build
# client.mk dirties .mozconfig.mk; restore it so the tree stays clean:
git checkout -- .mozconfig.mk && rm -f .mozconfig.out
```

Useful environment knobs honored by `mozconfig-linux.txt`:

- `RZ_MAKE_FLAGS` overrides the default `-j$(nproc)` make flags.
- `CCACHE_BASEDIR` overrides the ccache base dir (defaults to the parent
  of the source tree so multiple worktrees share one cache).

### Incremental rebuilds (fast edit/test loop)

After the first full build, rebuild only the subdirectory you changed:

```bash
make -C obj-linux-release/<subdir>
# if you touched layout/content/dom/parser sources, relink layout too:
make -C obj-linux-release/layout/build
```

`python3 scripts/gate.py --fast` automates this: it maps your
`nightly..HEAD` diff to the affected object subdirs and runs only the
matching `rzTests` filters. It is for inner-loop iteration only and is
never a merge gate.

## 2. Win32 Pentium II / Windows 95 MinGW cross-build

The cross mozconfig is `mozconfig-win32-pentium2.txt`. It cross-compiles
the suite for `i686-pc-mingw32` with `-march=pentium2 -mno-sse -mno-sse2`
(zero SSE/SSE2 instructions), targeting Windows 95/98/ME/NT4/2000/XP on
128 MB-256 MB RAM machines. Build output goes to `obj-win32-pentium2/`.

Prerequisites (checked by `python3 scripts/check_env.py --win32`):

- `i686-w64-mingw32-gcc`, `i686-w64-mingw32-g++`,
  `i686-w64-mingw32-objdump`, `i686-w64-mingw32-windres`
  (Debian/Ubuntu: `gcc-mingw-w64-i686` + `binutils-mingw-w64-i686`;
  Fedora: `mingw32-gcc` / `mingw32-gcc-c++` / `mingw32-binutils`;
  Arch: `mingw-w64-gcc` + `mingw-w64-binutils`)
- `nsinstall` on `PATH`, or a `MOZ_TOOLS` directory containing it
  (the mozconfig defaults `MOZ_TOOLS` to `$HOME/.local`)
- The cross shim tree `build/mingw32-cross/` (checked out with the repo)

```bash
MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build
git checkout -- .mozconfig.mk && rm -f .mozconfig.out
```

### Zero-SSE and Win95 import audits

Two audits run against the fresh Win32 tree (both are `gate.py` stages
when a fresh `obj-win32-pentium2`/`obj-win32-release` tree is present):

```bash
python3 scripts/check_no_sse.py obj-win32-pentium2/dist/bin
python3 scripts/check_win95_imports.py obj-win32-pentium2/dist/bin
```

- `check_no_sse.py` fails if any shipped `.exe`/`.dll` contains `%xmm`
  (SSE) instructions; MMX kernels must stay isolated in per-file `-mmmx`
  translation units gated at runtime via CPUID.
- `check_win95_imports.py` fails if any binary imports a Win2000+/XP+
  only API; see `scripts/data/win95_osr2_exports.json` for the allowed
  export set.

See `docs/pentium2-tuning.md` and `docs/win95-cross-audit.md` for the
tuning profile and audit details.

## 3. Windows VC6 SP5 native build (pointers)

RetroZilla must keep compiling with Visual C++ 6.0 SP5 on Windows for the
legacy Win9x/NT4 target. You do not need VC6 for day-to-day Linux work,
but every C/C++ change must remain VC6-safe:

- Read the portability contract in `AGENTS.md` section 2 (strict C89 in
  `.c` files, VC6-safe C++98 in `.cpp`, no C++11, 2,048-byte string
  literal limit, VC6 `for`-loop scoping quirk).
- `scripts/check_vc6_compat.py` enforces the mechanical rules on every
  commit (pre-commit hook) and over any diff range:
  `python3 scripts/check_vc6_compat.py --diff-range nightly..HEAD`.
- For an actual VC6 build, follow `scripts/VC6_RELEASE_CHECKLIST.md`
  (toolchain setup, `makefile.win`/`client.mk` invocation, and the
  release packaging steps).

## 4. Running the verification gate

`scripts/gate.py` is the single verification gate required before merging
to `nightly`:

```bash
python3 scripts/gate.py                  # all stages
python3 scripts/gate.py --card 182       # also check a card's boxes (board found via RZ_KANBAN_DIR or git config retrozilla.kanbandir)
python3 scripts/gate.py --stage build    # one stage only
python3 scripts/gate.py --fast           # inner loop only, NOT a merge gate
```

Stages: `vc6` (portability lint), `build` (Linux client.mk build),
`tests` (`scripts/run_modern_tests.py` over `rzTests`), `reftests`
(`scripts/run_reftests.py --fast`), `win95` and `no_sse` (Win32 audits,
`NOT RUN` when no fresh Win32 tree exists). `NOT RUN` is never a pass.

## 5. Optional external test corpora

Three optional suites live outside the source tree in a per-user cache
and are fetched by pinned, shallow importers (all Python 3 stdlib only):

```bash
python3 tools/import_test262.py         # tc39/test262 JS conformance subset
python3 tools/import_html5lib.py        # html5lib tree-construction cases
python3 tools/import_wpt_reftests.py    # WPT css-flexbox / CSS2 reftests
```

Cache and override conventions (card 180/183 pattern):

| Variable | Default | Purpose |
| :--- | :--- | :--- |
| `RZ_CACHE_DIR` | `${XDG_CACHE_HOME:-$HOME/.cache}/retrozilla` | base cache dir |
| `RZ_WPT_DIR` | `$RZ_CACHE_DIR/wpt` | WPT sparse checkout root |
| `RZ_TEST262_CASES` | `$RZ_CACHE_DIR/test262-cases.json` | Test262 cases JSON |
| `RZ_HTML5LIB_CASES` | `$RZ_CACHE_DIR/html5lib-cases.json` | html5lib cases JSON |

The importers keep everything outside the git tree; `import_wpt_reftests.py
--pin-check` verifies an existing WPT checkout against the pin in
`tests/suites.json` without network access. Run the suites with:

```bash
python3 scripts/run_test262.py
python3 scripts/run_html_tests.py --max 150
python3 scripts/run_reftests.py --suite css-flexbox-subset
```

`scripts/check_env.py` reports these corpora as `OPTIONAL` when fetched.
