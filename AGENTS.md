# RetroZilla Multi-Agent Operating Rules

Mission: Steward and modernize RetroZilla (Gecko 1.8.1) so modern websites render correctly on the oldest machines (Windows 95/98/ME/NT 3.51/NT 4.0/2000 and legacy Linux), even if slow.

## Role Separation: Orchestrator vs. Mistral Vibe CLI Workers

To run parallel implementation agents cleanly without objdir lock contention, broken VC6 builds, or conflicting edits across Gecko's 28,000-file tree, **all full builds, test runs, approvals, and merges are centralized in the orchestrator**.

### 1. Orchestrator-Only Authority
Only the **orchestrator** is permitted to:
- **Run full builds & tests:** Execute `make -f client.mk configure`, `make -f client.mk build`, standalone JS shell tests, and HTML/CSS/JS reftest runs (reusing test corpora from `../pbrowser/tests/reftests/` and `../pjs/tests/`).
- **Manage kanban state:** Create/assign cards in `kanban/01-backlog/`, move claimed cards to `02-in-progress/`, review `03-review/`, and move verified work to `04-done/` (or `05-blocked/`).
- **Approve & integrate:** Audit every worker diff for spec correctness, VC6/C++98 portability, and zero regressions before merging into `nightly` / `master`.

### 2. Mistral Vibe CLI Worker Rules
Workers handed a kanban card prompt **MUST**:
- **Stay strictly within `OWNS` files:** Only edit files listed in the card's `OWNS` section so parallel workers remain file-disjoint.
- **Never commit to `master`/`nightly`, merge, or move cards to `04-done/`:** Leave integration and final verification to the orchestrator.
- **Never run full `client.mk` builds** unless the card explicitly authorizes an incremental directory compile (e.g., `make -C obj-linux-release/<subdir>`).
- **Implement at the spec level:** Never hardcode site-specific or test-specific hacks in core layout/parser/JS code.
- **Keep patches self-contained and readable:** Match surrounding Gecko 1.8.1 style and indentation (2-space indent in Gecko C++, 4-space in `js/src/`).

---

## Mandatory VC6 / Win95 Portability Contract (CRITICAL)

RetroZilla's primary release target is **Windows 95 / NT 4.0 built with Visual C++ 6.0 SP5** (alongside modern Linux GCC 13+ for fast local development & testing). Every worker patch MUST obey:

1. **Strict C89 in `.c` files (`js/src/`, `nsprpub/`, `security/`, `modules/`):**
   - Declare ALL local variables at the top of a `{ ... }` block (no mid-block declarations, no `for (int i = 0; ...)`).
   - No `//` comments in pure C89 files if surrounding code uses `/* ... */`.
   - Use SpiderMonkey/NSPR typedefs (`JSBool`, `jsint`, `jsuint`, `PRInt32`, `PRUint32`) — do NOT assume `<stdint.h>` or `<stdbool.h>` exist on VC6.
2. **Strict C++98 / VC6-safe C++ in `.cpp` / `.h` files (`layout/`, `content/`, `parser/`, `dom/`, `netwerk/`):**
   - **NO C++11+ features:** no `auto` type deduction, no `nullptr` (use `nsnull`), no range-based `for`, no lambdas, no `override`/`final`, no `enum class`, no `>>` closing nested templates without a space (`nsTArray<nsRefPtr<Foo> >`).
   - **VC6 `for`-loop scoping quirk:** VC6 leaks `for (PRInt32 i = 0; ...)` into the enclosing scope — never declare two sibling `for (PRInt32 i = ...)` loops in the same block; declare `PRInt32 i;` once or use distinct names.
   - Use Gecko/XPCOM primitives (`nsString`, `nsAutoString`, `nsCOMPtr`, `nsVoidArray`, `PRBool`, `PR_TRUE`, `PR_FALSE`) rather than STL containers.
3. **Win95 API floor:**
   - Guard any Linux/POSIX-only code with `#ifdef XP_UNIX` / `#ifndef XP_WIN`.
   - Never call WinXP/Vista+ Win32 APIs unconditionally in `widget/` or `xpcom/`.

---

## Branch Management & Git Hygiene Standards

Keep git history clean, linear, and easy to bisect or upstream:

1. **Branch hierarchy:**
   - `master`: Clean mirror of upstream `rn10950/RetroZilla`. Never commit directly to `master`.
   - `nightly`: Primary integration branch (matches `contributing.md`). Always green, always builds on Ubuntu 24.04 (GCC 13), and always passes `scripts/check_vc6_compat.py`.
   - `feat/<id>-<slug>` or `fix/<id>-<slug>`: One short-lived branch per kanban card, branched from `nightly` (e.g., `git checkout -b feat/003-json nightly`).
2. **Before branching:**
   - Ensure `git status --short` is clean on `nightly` (never leave `.mozconfig.mk` dirty — run `git checkout -- .mozconfig.mk` if `client.mk` touched it).
3. **Commit discipline:**
   - Keep commits self-contained, descriptive, and scoped to one kanban card.
   - The `.git/hooks/pre-commit` hook runs `scripts/check_vc6_compat.py` automatically — never bypass it with `--no-verify`.
   - Never commit build outputs (`obj-*/`, `*.o`, `*.so`, `*.a`, `*.dll`), temp files, or unrelated formatting churn.
4. **Verification gate required BEFORE merging into `nightly`:** run the single gate
   `python3 scripts/gate.py --card <NNN>` (kanban card 116). It prints `PASS`, `FAIL` or
   `NOT RUN` for every stage — `vc6` (`check_vc6_compat.py --diff-range nightly..HEAD`),
   `build` (`MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build`), `tests`
   (`run_modern_tests.py`, which covers xpcshell JS, in-browser JS and asserting HTML
   pages under `xvfb-run`), `reftests` (fast subset, once card 111 lands) and `win95`
   (import audit, needs a Win32 tree). `NOT RUN` is never a pass, and with `--card` the
   gate also fails while the card has unchecked acceptance boxes or `known_fail`
   entries. A card may move to `04-done/` only when the gate exits 0.
5. **Merging & cleanup:**
   - Merge into `nightly` using `--no-ff` (or fast-forward if single clean commit), move the card from `kanban/02-in-progress/` (or `03-review/`) to `kanban/04-done/` with `STATUS: done`, and delete the merged feature branch (`git branch -d feat/<id>-<slug>`).
   - If a card is blocked by a missing dependency or unresolved build error, do NOT merge — move it to `kanban/05-blocked/`, record the exact blocker in `NOTES:`, and move on to the next unblocked card.

---

## Orchestrator / Autonomous Loop
1. **Pick next unblocked card** from `kanban/01-backlog/` (highest priority `P0` → `P1` → `P2` whose `DEPENDS_ON` cards are in `04-done/`), move it to `02-in-progress/`, and set `STATUS: in-progress`, `CLAIMED_BY`, and `BRANCH`.
2. **Create feature branch** from `nightly` and implement strictly within the card's `OWNS` files following the VC6 / C89 / C++98 contract.
3. **Run the verification gate** (VC6 check, incremental/full build, `xpcshell` / `rzTests` / `../pbrowser/tests/reftests/` tests).
4. **Land & advance:** Merge into `nightly`, move the card to `04-done/`, delete the merged feature branch, and pick the next card.
