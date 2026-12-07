# RetroZilla Repository & Engineering Guide

RetroZilla is a Gecko 1.8.1 / SeaMonkey browser codebase targeting **Windows 95 / 98 / ME / NT 3.51 / NT 4.0 / 2000** (Pentium II, zero SSE, Visual C++ 6.0 SP5 / MinGW-w64) and **Linux** (GCC 13+). This file documents the repository layout, portability constraints, coupled files, and build/test standards.

---

## 1. Repository Map

| Area | Path | Style / Language |
| :--- | :--- | :--- |
| JS Engine (SpiderMonkey) | `js/src/`, `js/jsd/` | Strict C89, 4-space indent |
| CSS Parser, Cascade & Style | `layout/style/` | VC6-safe C++98, 2-space indent |
| Layout Frames (Flex, Grid, Block, SVG) | `layout/generic/`, `layout/base/`, `layout/svg/` | VC6-safe C++98, 2-space indent |
| DOM Shims & Window Globals | `dom/src/base/shims/` | VC6-safe C++98, 2-space indent |
| Content / HTML Elements | `content/base/src/`, `content/html/` | VC6-safe C++98, 2-space indent |
| HTML Parser & Tag Tables | `parser/htmlparser/` | VC6-safe C++98, 2-space indent |
| Networking (HTTP/TLS) | `netwerk/protocol/http/src/` | VC6-safe C++98, 2-space indent |
| Image Decoders & Graphics | `modules/libpr0n/`, `gfx/` | C89 / VC6-safe C++98 |
| Regression Tests & Sidecars | `rzTests/`, `rzTests/expectations/` | HTML / JS + per-test JSON |
| Build, Gate & Audit Scripts | `scripts/`, `tests/` | Python 3 stdlib only |

---

## 2. Mandatory VC6 SP5 / C89 / C++98 / Win95 Portability Contract

RetroZilla must continue compiling with **Visual C++ 6.0 SP5** and **MinGW-w64 (`-march=pentium2 -mno-sse -mno-sse2`)** for Windows 95 / NT 4.0 as well as **Linux GCC 13+**. Every patch must obey:

1. **Strict C89 in `.c` files (`js/src/`, `nsprpub/`, `security/`, `modules/`):**
   - Declare all local variables at the top of a `{ ... }` block (no mid-block declarations, no `for (int i = 0; ...)`).
   - Use `/* ... */` comments where surrounding code is pure C89.
   - Use SpiderMonkey/NSPR typedefs (`JSBool`, `jsint`, `jsuint`, `PRInt32`, `PRUint32`). Do not assume `<stdint.h>` or `<stdbool.h>` exist on VC6.
   - In `js/src/`: keep bytecode `nuses`/`ndefs` in `jsopcode.tbl` strictly balanced with `jsinterp.c` stack pushes/pops (`cg->stackDepth` / `script->depth`) and root JS values across GC-capable calls (`SAVE_SP_AND_PC`).

2. **Strict VC6-safe C++98 in `.cpp` / `.h` files (`layout/`, `content/`, `parser/`, `dom/`, `netwerk/`, `gfx/`):**
   - **No C++11+ features:** no `auto`, no `nullptr` (use `nsnull`), no range-based `for`, no lambdas, no `override`/`final`, no `enum class`, no unspaced nested template closings (write `nsTArray<nsRefPtr<Foo> >`).
   - **VC6 `for`-loop scoping quirk:** VC6 leaks `for (PRInt32 i = 0; ...)` into the enclosing scope. Never declare two sibling `for (PRInt32 i = ...)` loops in the same block; declare `PRInt32 i;` once or use distinct names.
   - **VC6 string literal limit:** Keep each `static const char` string literal **≤ 2,048 bytes** (split longer inline JS shims into multiple literals assembled with `nsCAutoString`).
   - **No C99 `<math.h>` helpers:** Avoid `cbrt()`, `fmax()`, `round()`, etc.; use C89 `<math.h>` (`pow`, `sin`, `cos`, `floor`).
   - **Win32 `PRUnichar` vs `jschar`:** On Linux both are `unsigned short`, while on Win32 `PRUnichar` is `wchar_t`. Always cast explicitly with `NS_REINTERPRET_CAST(const PRUnichar*, JS_GetStringChars(...))`.
   - Prefer Gecko/XPCOM primitives (`nsString`, `nsAutoString`, `nsCOMPtr`, `nsVoidArray`, `PRBool`, `PR_TRUE`, `PR_FALSE`) over STL containers.

3. **Windows 95 API & Pentium II CPU Floor:**
   - Guard POSIX/Linux-only code with `#ifdef XP_UNIX` / `#ifndef XP_WIN`.
   - Never call Win2000+/XP/Vista+ Win32 APIs unconditionally; use `GetProcAddress` with a Win95-safe fallback.
   - Never emit SSE/SSE2 (`%xmm`) instructions in Win32 Pentium II builds; any MMX/SIMD kernel must have a matching scalar fallback and a runtime CPU gate.

4. **License Compatibility:**
   - This repository is tri-licensed **MPL 1.1 / GPL 2.0 / LGPL 2.1**. Do **not** copy MPL 2.0-only code from modern Firefox.

---

## 3. Coupled Files You Must Keep in Sync

When changing code in these areas, always update their companion files in the same commit:

- **New `.c` / `.cpp` source files:** Add to the directory's `Makefile.in` (`CSRCS`, `CPPSRCS`, or `SHIM_CPPSRCS`, including `WINNT` rules where present).
- **New HTML tags:** Keep `parser/htmlparser/public/nsHTMLTagList.h` and `gHTMLElements[]` in `parser/htmlparser/src/nsElementTable.cpp` aligned index-for-index (verified automatically by `scripts/check_vc6_compat.py`).
- **New CSS properties/keywords:** Keep `layout/style/nsCSSPropList.h`, `layout/style/nsCSSProps.cpp`, and `layout/style/nsCSSKeywordList.h` synchronized.
- **New Window / DOM JS shims:** Add a standalone file under `dom/src/base/shims/` and register it in `dom/src/base/shims/nsRZShimRegistry.h`, `nsRZShimRegistry.cpp`, and `dom/src/base/Makefile.in` instead of adding inline shims to `nsDOMClassInfo.cpp`.
- **New browser tests in `rzTests/`:**
  - Add a per-test sidecar `rzTests/expectations/<test-stem>.json` (e.g., `{"file": "rz-my-feature.htm", "min_pass": 10}`) rather than editing `rzTests/expected-results.json`.
  - `.js` tests in `rzTests/` run in **both** `xpcshell` and the browser and must print at least one `PASS` line.
- **`.mozconfig.mk` / `.mozconfig.out`:** `make -f client.mk build` dirties `.mozconfig.mk`, so run `git checkout -- .mozconfig.mk && rm -f .mozconfig.out` afterward.

---

## 4. Building, Testing & Verification Standards

### Builds
- **Linux (dev/test):**
  ```bash
  MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build
  git checkout -- .mozconfig.mk && rm -f .mozconfig.out
  ```
- **Incremental subdir compile (fast edit/test loop):**
  ```bash
  make -C obj-linux-release/<subdir> && make -C obj-linux-release/layout/build
  ```
- **Win32 Pentium II cross-build (MinGW-w64):**
  ```bash
  MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build
  git checkout -- .mozconfig.mk && rm -f .mozconfig.out
  ```

### Verification Gate (Required Before Merging to `nightly`)
Run the single verification gate:
```bash
python3 scripts/gate.py
```
It reports `PASS`, `FAIL`, or `NOT RUN` for every stage:
- `vc6`: `scripts/check_vc6_compat.py --diff-range nightly..HEAD`
- `build`: Linux `client.mk build` (`mozconfig-linux.txt`)
- `tests`: `scripts/run_modern_tests.py` (`rzTests` xpcshell JS, in-browser JS, and asserting HTML pages)
- `reftests`: `scripts/run_reftests.py --fast`
- `win95`: `scripts/check_win95_imports.py` (when a fresh `obj-win32-pentium2` or `obj-win32-release` tree is present; defaults to `scripts/data/win95_osr2_exports.json`)
- `no_sse`: `scripts/check_no_sse.py` (when a fresh Win32 build tree is present)

`NOT RUN` is never a pass. For fast edit/test inner loops (never a merge gate), use `python3 scripts/gate.py --fast` to run `vc6` plus incremental subdir builds and targeted tests.

### Targeted Test & Audit Runners
- Single `rzTests` filter: `python3 scripts/run_modern_tests.py --only <substr>`
- CSS Flexbox WPT reftests: `python3 scripts/run_reftests.py --suite css-flexbox-subset`
- Test262 JS conformance subset: `python3 scripts/run_test262.py`
- HTML5 parser tree-construction suite: `python3 scripts/run_html_tests.py --max 150`
- Win32 Pentium II zero-SSE audit: `python3 scripts/check_no_sse.py obj-win32-pentium2/dist/bin`
- Opt-in live-site visual scoreboard (never gates merges): `python3 scripts/site_scoreboard.py`

### Engineering & Testing Practices
- **Fix root causes cleanly:** Prefer general, spec-compliant changes over site-specific or test-specific workarounds.
- **Verify changes end-to-end:** Add or update regression tests for behavioral changes; verify browser/web-facing changes in the browser binary (not only `xpcshell`).
- **Keep baselines honest:** Do not lower `min_pass`, delete failing assertions, or add regressions to `known_fail` to make a run pass; track separate bugs separately.
- **Isolate test state:** Run headless browser tests with a temporary `HOME` and keep downloads or scratch outputs outside the repository (e.g., `/tmp`).

---

## 5. Git Hygiene & Workflow

- **Branches:**
  - `master` mirrors upstream `rn10950/RetroZilla`. Never commit directly to `master`.
  - `nightly` is the default integration branch. Keep it clean and always green.
  - Develop on short-lived feature branches (`feat/<slug>` or `fix/<slug>`) branched from `nightly`.
- **Commits, PRs, and Comments:**
  - Keep commits focused and self-contained.
  - **No em-dashes:** Do not use em-dashes (U+2014) in commit messages, commit descriptions, pull request titles or bodies, or code comments. Rephrase using commas, colons, parentheses, or separate sentences instead.
  - Never bypass `.git/hooks/pre-commit` (`--no-verify`), which runs `scripts/check_vc6_compat.py`.
  - Never commit build outputs (`obj-*/`, `*.o`, `*.so`, `*.a`, `*.dll`, `*.exe`) or temporary files.
- **Optional Kanban & Multi-Worktree Development:**
  - Tracked work items live in `kanban/` (`01-backlog/`, `02-in-progress/`, `04-done/`, `05-blocked/`), with `DEPENDS_ON` and `OWNS` fields to keep parallel work file-disjoint across separate `git worktree` checkouts.
  - When working on a tracked card, run `python3 scripts/gate.py --card <NNN>` (which also checks acceptance boxes and `known_fail` entries) before moving the card to `04-done/`.

---

## 6. AI Context Efficiency & Modularity Discipline

RetroZilla is primarily developed by AI coding agents working in parallel across `git worktree` checkouts. Keep files small, seams explicit, and checks mechanical so agents spend minimal context reading code and rarely collide on merges:

1. **Read Subsystem `MODULE_MAP.md` First:** Before opening a multi-thousand-line monolith, read the directory's compact `MODULE_MAP.md` (<= 120 lines) when present (`js/src/`, `layout/style/`, `layout/generic/`, `dom/src/base/`, `gfx/src/`, `netwerk/protocol/http/src/`). It lists key files, entry symbols, coupled files, and exact incremental build/test commands.
2. **200 to 600 LOC Target for New Feature TUs:** Place new features in cohesive 200 to 600 line translation units rather than appending into monoliths over 2,500 LOC (`nsCSSParser.cpp`, `jsparse.c`, `nsDOMClassInfo.cpp`, `nsGlobalWindow.cpp`, `nsWindow.cpp`, `nsRuleNode.cpp`).
3. **Seam-First Rule (`check_vc6_compat.py` warns above +80 net lines):** If a task requires adding more than 80 net lines to an existing C/C++ file larger than 2,500 LOC, either place the implementation in an existing extracted feature TU or land a pure mechanical seam extraction commit first.
4. **Zero Ad-Hoc Platform Probes:** Do not add raw `GetProcAddress`, `GetVersionEx`, `GlobalMemoryStatus`, or inline `cpuid` assembly in feature code. Centralize CPU ISA/quirk traits in `config/rz_cpu_caps.h` and OS/API dynamic probes in `config/rz_os_caps.h` (`gfx/src/nsRZOsCaps.cpp`).
5. **Zero Unchunked or Eager Optional JS Shims:** Never embed JS string literals longer than 1,800 bytes (VC6 SP5 C2026 limit is 2,048 bytes, enforced by `scripts/check_vc6_compat.py`), and do not add new eager `RZShimEvalOnWindow` calls on `SetNewDocument` for optional APIs. Register shims in `dom/src/base/shims/nsRZShimRegistry.cpp` as chunked descriptors.
6. **Keep Coupled Tables Synchronized:** Never modify one side of a coupled table without its companion (`js/src/Makefile.in` with `js/src/js.mak`; `parser/htmlparser/public/nsHTMLTagList.h` with `nsElementTable.cpp`; `layout/style/nsCSSPropList.h` with `nsCSSProps.cpp`; `dom/public/nsIDOMClassInfo.h` with `nsDOMClassInfo.cpp` / `nsDOMClassInfoTable.h`). All four pairs are checked automatically by `scripts/check_vc6_compat.py`.
7. **Keep `MODULE_MAP.md` Current:** Whenever a commit adds, renames, or splits a `.c`/`.cpp` file in a mapped subsystem, update that directory's `MODULE_MAP.md` in the same commit (keeping it <= 120 lines).
8. **Fast Inner Loop, Full Merge Gate:** Use `python3 scripts/gate.py --fast` during iteration, and always run full `python3 scripts/gate.py` (plus `--card <NNN>` for tracked cards) before merging to `nightly`.
