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
| MinGW Cross Wrappers & CRT Shims | `build/mingw32-cross/` | POSIX `sh` (`dash`) / strict C89 |
| Fuzz Harnesses (Linux/Clang) | `fuzz/` | C++98 + `libFuzzer` (opt-in, not in default `DIRS`) |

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
   - **Win32 `NS_METHOD` vs `nsresult`:** On Win32, `NS_METHOD` expands to `__stdcall` while `nsresult` does not. Keep method declarations and definitions strictly matched (a mismatch compiles on Linux and breaks VC6/MinGW Win32).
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
  - Tag key assertions with `PASS [assertion-id]: ...` / `FAIL [assertion-id]: ...` so gate checks and negative-control proof runs can verify specific assertions.
  - Sidecars may include `"prefs": {"pref.name": value}` (seeded into a throwaway profile's `user.js`) and `"proof": {"prefs": {...}, "expect_fail": ["assertion-id"]}` for automated negative-control verification.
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
  The POSIX-`sh` (`dash`-compatible) cross wrappers in `build/mingw32-cross/i686-w64-mingw32-{gcc,g++}` automatically compile and link `build/mingw32-cross/mingw_crt_compat.c` into `$MOZ_OBJDIR/build/mingw32-cross/mingw_crt_compat.o` (host-side C89 unit test: `build/mingw32-cross/test_mingw_crt_compat.c`).
- **Worktree builds & env overrides:** Secondary `git worktree` checkouts can hold stale `obj-*` trees or omit `obj-win32-pentium2`. For script or test work without rebuilding, `scripts/run_modern_tests.py` honors `RZ_BIN_DIR` and `RZ_RZTESTS_DIR`, and `scripts/gate.py` finds the personal kanban board (outside the repo) via `RZ_KANBAN_DIR` or `git config retrozilla.kanbandir` (see section 5).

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

`NOT RUN` is never a pass. For fast edit/test inner loops (never a merge gate), use `python3 scripts/gate.py --fast` to run `vc6` plus incremental subdir builds and targeted tests. For tracked cards (`--card <NNN>`, enforced for `ID >= 218` or `CREATED >= 2026-12-08`), every acceptance box must end with `(test: <rztest-or-unittest>[#id])`, `(gate: <stage>)`, or `(manual: <reason>)` (at most 50% manual), and feature-area cards must link at least one test with a passing `"proof"` block or declare `PROOF: none (<reason>)` in the card header (see `kanban/README.md`).

### Targeted Test & Audit Runners
- Single `rzTests` filter: `python3 scripts/run_modern_tests.py --only <substr>`
- Negative-control proof run: `python3 scripts/run_modern_tests.py --proof --only <file>`
- Machine-readable results: `python3 scripts/run_modern_tests.py --results-json /tmp/results.json`
- CSS Flexbox WPT reftests: `python3 scripts/run_reftests.py --suite css-flexbox-subset`
- Test262 JS conformance subset: `python3 scripts/run_test262.py`
- HTML5 parser tree-construction suite: `python3 scripts/run_html_tests.py --max 150`
- Win32 Pentium II zero-SSE audit: `python3 scripts/check_no_sse.py obj-win32-pentium2/dist/bin`
- Fuzz harnesses (Linux/Clang, `fuzz/`): resolve XPCOM bin dir via `MOZILLA_FIVE_HOME`, `/proc/self/exe`, then `RZ_FUZZ_DEFAULT_BIN_DIR`, aborting loudly on init failure; run `fuzz_image_decoders` under `xvfb-run -a` on GTK2 builds.
- Opt-in live-site visual scoreboard (never gates merges): `python3 scripts/site_scoreboard.py`

### Engineering & Testing Practices
- **Fix root causes cleanly:** Prefer general, spec-compliant changes over site-specific or test-specific workarounds.
- **Verify changes end-to-end with negative controls:** Add or update regression tests for behavioral changes and verify browser/web-facing changes in the browser binary (not only `xpcshell`). Confirm each new behavior test FAILS when the feature or fix is turned off (via pref or temporary revert) and PASSES with it on.
- **Separate implementation from verification:** For non-trivial changes or tracked cards, have an independent reviewer or verifier re-run evidence, negative controls, and code review before ticking acceptance boxes or merging.
- **Keep baselines and criteria honest:** Do not lower `min_pass`, delete failing assertions, add regressions to `known_fail`, or edit acceptance criteria to make a run pass. If a requirement or criterion has a wrong premise or is blocked, stop, record the evidence (move the card to the `05-blocked/` lane of the personal board), and propose the fix explicitly.
- **Isolate test state & bound browser runs:** Run headless browser tests with a temporary `HOME` and keep downloads or scratch outputs outside the repository (e.g., `/tmp`). RetroZilla creates `$HOME/.retrozilla/appreg` and `$HOME/.retrozilla/default/<8-char-salt>.slt/` (via `-CreateProfile default`), reading `user.js` and legacy DBM NSS `cert8.db`/`key3.db`/`secmod.db` (not `cert9.db`). Always wrap `xvfb-run` / `retrozilla` invocations in `timeout` so a stalled page cannot hang indefinitely. When testing Linux Landlock confinement, place the temporary `HOME` under `/var/tmp` rather than `/tmp` because Landlock permits `/tmp`.

---

## 5. Git Hygiene & Workflow

- **Branches & Releases (see `docs/RELEASING.md`):**
  - `master` mirrors upstream `rn10950/RetroZilla`. Never commit or push directly to `master`.
  - `nightly` is the default integration branch (`xpfe/bootstrap/version.txt` ends in `pre`, e.g. `2.4.0pre`). Keep it clean and always green.
  - `release/X.Y` branches stabilize a release series (cut from `nightly` via `python3 scripts/release.py cut X.Y`).
  - Develop on short-lived feature branches (`feat/<slug>` or `fix/<slug>`) branched from `nightly`.
  - Run `python3 scripts/setup_dev.py` once on any fresh clone to configure `core.hooksPath = .githooks` (`pre-commit`, `commit-msg`, `pre-push`).
  - Never bump `xpfe/bootstrap/version.txt`, cut release branches, or create `v*` tags manually; use `python3 scripts/release.py` (`check`, `bump`, `cut`, `package`, `tag`) and require `python3 scripts/gate.py --release` (zero `NOT RUN` stages).
- **Commits, PRs, and Comments:**
  - Keep commits focused and self-contained.
  - **No em-dashes:** Do not use em-dashes (U+2014) in commit messages, commit descriptions, pull request titles or bodies, or code comments. Rephrase using commas, colons, parentheses, or separate sentences instead.
  - Never bypass `.githooks/pre-commit`, `.githooks/commit-msg`, or `.githooks/pre-push` (`--no-verify`). `pre-commit` runs `scripts/check_vc6_compat.py`; `commit-msg` runs `scripts/check_commit_msg.py`.
  - Never commit build outputs (`obj-*/`, `*.o`, `*.so`, `*.a`, `*.dll`, `*.exe`) or temporary files.
- **Commit Messages (enforced by `scripts/check_commit_msg.py`):**
  - Subject: `type(scope): summary`, imperative mood, at most 72 characters, no trailing period. Types: `feat`, `fix`, `perf`, `refactor`, `docs`, `test`, `build`, `ci`, `chore`, `revert`.
  - Body: required for `feat`, `fix`, `perf`, `refactor`, and `build`. One to three short lines (at most 100 characters each) saying **why** the change was made. The diff already shows what changed. Leave a blank line after the subject.
  - Be self-contained: do not cite card numbers or use a `kanban` scope in commit messages, PR titles, or PR bodies, because the board is not in the repository and a reference would point at nothing for anyone who clones it. Describe the problem and the fix in plain words instead.
  - Keep one logical change per commit. Do not make separate commits for moving or ticking cards; the board is not tracked.
  - Check an existing range with `python3 scripts/check_commit_msg.py --range nightly..HEAD`. Hooks live in `.githooks/` and are activated with `python3 scripts/setup_dev.py`.
- **Personal Kanban Board (never committed):**
  - The board that tracks work (`01-backlog/`, `02-in-progress/`, `03-review/`, `04-done/`, `05-blocked/`, plus its README and TEMPLATE) lives **outside the repository** in a separate directory, not in `kanban/`. `/kanban/` is in `.gitignore`. Never `git add`, commit, or push cards, board files, or card moves, and do not mention card numbers in commits or pull requests.
  - Tools find the board through `RZ_KANBAN_DIR`, or else `git config retrozilla.kanbandir <path>` (stored in the shared `.git/config`, so every `git worktree` sees it). Set it once per clone. When neither is set, `scripts/gate.py --card` reports a clear "board not configured" problem instead of guessing.
  - Cards use `DEPENDS_ON` and `OWNS` fields to keep parallel work file-disjoint across separate `git worktree` checkouts. Claim a card only when all `DEPENDS_ON` cards are in `04-done/`, and never run overlapping `OWNS` in parallel.
  - When working on a card, run `python3 scripts/gate.py --card <NNN>` (which checks linked acceptance-box evidence, negative-control proof runs, and `known_fail` entries) before moving the card to `04-done/`. The gate finds the card in the `02-in-progress/` or `03-review/` lane of the board. Move blocked or wrong-premise cards to `05-blocked/` with evidence rather than editing their criteria.
  - Work products that belong in the repository (documentation, tests, audit write-ups under `docs/`) are committed normally, with a self-contained message. Only the cards themselves stay out.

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
