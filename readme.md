# RetroZilla (Modernized Continuation)

An actively maintained fork of **[rn10950/RetroZilla](https://github.com/rn10950/RetroZilla)** (Gecko 1.8.1 / SeaMonkey Suite), modernizing the JavaScript engine, CSS layout engine, HTML parser, and Web Platform APIs so modern websites render on the oldest PCs — **Windows 95 / 98 / ME / NT 3.51 / NT 4.0 / 2000** (Pentium II, zero SSE) and legacy/modern **Linux**.

- **Default branch:** `nightly` (active development; always kept green against `scripts/gate.py`)
- **Upstream baseline:** `master` (clean mirror of `rn10950/RetroZilla`)
- **License:** Tri-licensed **MPL 1.1 / GPL 2.0 / LGPL 2.1** (inherited from Mozilla / Gecko 1.8.1 — no MPL 2.0-only code is merged)

---

## Supported Platforms & Hardware Floor

- **Windows:** Windows 95, Windows 98, Windows ME, Windows NT 3.51, Windows NT 4.0, Windows 2000 (and XP/2003)
- **Linux:** Modern Linux x86_64/x86 (GCC 13+, primary development & automated test host)
- **CPU floor (Win32 Pentium II build):** Pentium II (`-march=pentium2 -mno-sse -mno-sse2`, audited to **0 SSE/`%xmm`** instructions across all 107 PE32 binaries, with MMX-accelerated compositing/image kernels verified against scalar fallbacks)

> **Windows 95 release status:** The Linux build and MinGW Win32 Pentium II cross-build compile cleanly and pass automated Win95 import auditing (`scripts/check_win95_imports.py`, 19,982 imports checked) and zero-SSE auditing (`scripts/check_no_sse.py`). Static MinGW runtime linking (`Card 179`) and physical Windows 95 boot verification (`Card 122`) are still in progress; see [docs/win95-cross-audit.md](docs/win95-cross-audit.md).

---

## What's Modernized on `nightly`

Compared to upstream RetroZilla (Firefox 2 / ES3 / CSS 2.1 / DOM Level 2 + TLS 1.2), `nightly` adds:

### JavaScript Engine (`js/src/`, SpiderMonkey 1.7+)
- **ES6–ES2020 syntax:** `let`/`const`, arrow functions (`=>`), template literals, destructuring & default parameters, rest/spread (`...`), `class` / `extends` (including `extends HTMLElement`), generators, native `Promise`, `async`/`await`, optional chaining (`?.`), nullish coalescing (`??`), logical assignment (`??=`/`||=`/`&&=`), optional `catch` binding.
- **Built-ins & Modules:** `JSON.parse`/`stringify`, ES5/ES6 `Object.*` reflection (`defineProperty`, `create`, `getPrototypeOf`, `keys`/`values`/`entries`/`assign`/`freeze`), `Map`/`Set`/`WeakMap`/`WeakSet`, `Symbol`/`for..of`, `<script type="module">`, `<script type="importmap">`, and dynamic `import()`.

### CSS & Layout (`layout/`)
- **Modern CSS syntax & cascade:** `var()` custom properties, CSS Cascade 5 `@layer` (document-wide ordering with specificity & `!important` inversion), CSS Nesting (`&`), `@supports`, `:is()`/`:where()`/`:not()`, CSS Color 4 (`rgb(R G B / A)`, `currentColor`), CSS Color 5 `light-dark()`, CSS Values 4 `min()`/`max()`/`clamp()`/`calc()`, `rem`/`vw`/`vh`, `position: sticky`, unprefixed `box-sizing`/`border-radius`/2D `transform`/gradients/`background-size`.
- **CSS Flexbox (`nsFlexContainerFrame`):** Fixed & `auto` margins in both axes, CSS Flexbox §4.5 `min-width: auto` / `min-height: auto`, anonymous flex-item block wrapping, inline blockification, `align-items`/`align-self`/`baseline`, column fit-content sizing (**25/40 PASS** on WPT `css-flexbox-subset`, up from 4/40).
- **CSS Grid (`nsGridContainerFrame`):** Basic grid layout with `fr`, `repeat()`, `gap`, and implicit auto tracks.

### DOM, HTML & Web APIs (`dom/`, `content/`, `parser/`, `netwerk/`)
- **Web Components & HTML5 `<template>`:** `window.customElements`, `Element.prototype.attachShadow` (`open`/`closed`), `<slot>` projection (`assignedNodes`/`assignedElements`), Declarative Shadow DOM (`<template shadowrootmode=...>`), and inert `<template>` parsing with `HTMLTemplateElement.content`.
- **Modern Web APIs:** `querySelector`/`querySelectorAll`, `classList`, `dataset`, `CustomEvent`, `URL`/`URLSearchParams`, `fetch`/`Headers`/`Request`/`Response`, `FormData`/`Blob`/`AbortController`, RFC 6455 `WebSocket`, per-origin SQLite `localStorage`, `MutationObserver`, `IntersectionObserver`, `ResizeObserver`, `crypto.getRandomValues`, `window.console`, `window.performance` (High Resolution Time + User Timing), and modern `CanvasRenderingContext2D` (`Path2D`, `ellipse`, `setLineDash`).

### Current Known Gaps & Roadmap
Tracked in [kanban/01-backlog/](kanban/01-backlog/) and [docs/live-site-audit-2026-12-06.md](docs/live-site-audit-2026-12-06.md):
- **Active JS gaps:** ES6 object method shorthand, computed property names, RegExp `u`/`s`/`y`/`d` flags, `for-of` destructuring, `Proxy`/`Reflect`.
- **Active CSS/Layout gaps:** Grid `minmax()`/`grid-template-areas`, multi-line Flex `align-content`/`order`, `display: contents`, CSS logical properties, `mask-image`, `::backdrop`/`:not(a, b)`, `@font-face` WOFF loading.
- **Active HTML/Media gaps:** HTML5 SVG/MathML foreign-content parsing, adoption agency/foster parenting, `<details>`/`<summary>`, `<dialog>`, SVG-as-image (`<img src="...svg">`), WebP, Brotli (`br`), and HTML5 `<video>`/MSE.

---

## Building From Source

### 1. Linux (GCC 13+, Fast Local Dev & Testing)

Requires standard X11/GTK2 development libraries, `autoconf2.13`, `perl`, `zip`, `python3`, and optionally `ccache`, `Xvfb`, and ImageMagick (`import` / `identify`) for automated tests.

```bash
MOZCONFIG="$PWD/mozconfig-linux.txt" make -f client.mk build
# Restore .mozconfig.mk if client.mk touched it:
git checkout -- .mozconfig.mk && rm -f .mozconfig.out

# Run the browser (use a throwaway HOME for testing):
./obj-linux-release/dist/bin/retrozilla https://www.wikipedia.org/
```

### 2. Win32 / Pentium II Cross-Build on Linux (MinGW-w64)

Produces zero-SSE Pentium II Win32 binaries (`obj-win32-pentium2/dist/bin/retrozilla.exe`):

```bash
MOZCONFIG="$PWD/mozconfig-win32-pentium2.txt" make -f client.mk build
git checkout -- .mozconfig.mk && rm -f .mozconfig.out

# Verify Win95 API floor and zero SSE/%xmm instructions:
python3 scripts/check_win95_imports.py obj-win32-pentium2/dist/bin
python3 scripts/check_no_sse.py obj-win32-pentium2/dist/bin
```

### 3. Native Windows Build (Visual C++ 6.0 SP5 + MozillaBuild 1.2)

Upstream RetroZilla's classic Windows 2000 SP4 / XP / 2003 x86 VC6 SP5 build path is preserved and enforced on every commit via `scripts/check_vc6_compat.py`:

1. Install Visual Studio 6.0, [MozillaBuild 1.2](https://ftp.mozilla.org/pub/mozilla/libraries/win32/MozillaBuildSetup-1.2.exe), [VC6 SP5](https://github.com/rn10950/RetroZillaWeb/releases/download/0/vs6sp5.exe) (not SP6), and [VC6 Processor Pack](https://github.com/rn10950/RetroZillaWeb/releases/download/0/vcpp5.exe). *(On Windows XP/2003 x64, use [MozillaBuild 1.5](https://ftp.mozilla.org/pub/mozilla/libraries/win32/MozillaBuildSetup-1.5.exe) from a 32-bit `C:\WINDOWS\SysWOW64\cmd.exe` prompt.)*
2. Place the source in a path without spaces (e.g. `C:\projects\RetroZilla`).
3. Start `start-msvc6.bat` in `C:\mozilla-build\`. (If `VC6` isn't auto-detected, add `SET VC6DIR=C:\Program Files\Microsoft Visual Studio\VC98` after `SET MOZILLABUILD=...`.)
4. Copy `mozconfig-suite.txt` to `mozconfig` and set `MOZ_OBJDIR` to a directory outside or adjacent to the source tree.
5. Run `make -f client.mk configure build`.
6. To build an installer: run `make installer` inside `<OBJDIR>/xpinstall`.

---

## Verification Gate & Test Suites

All changes merged to `nightly` must pass the single verification gate (~2.5 min on Linux):

```bash
python3 scripts/gate.py
```

Individual test & audit runners:
- **VC6 / C89 / C++98 portability check:** `python3 scripts/check_vc6_compat.py --diff-range master..HEAD`
- **Modern JS + in-browser HTML assertions (`rzTests/`):** `python3 scripts/run_modern_tests.py`
- **WPT CSS Flexbox pixel reftests:** `python3 scripts/run_reftests.py --suite css-flexbox-subset`
- **Test262 JS conformance subset:** `python3 scripts/run_test262.py`
- **html5lib tree-construction parser tests:** `python3 scripts/run_html_tests.py --max 150`
- **Opt-in live-site scoreboard (screenshots + GDB backtraces in `/tmp`):** `python3 scripts/site_scoreboard.py`
- **Win95 import & zero-SSE audits:** `scripts/check_win95_imports.py` & `scripts/check_no_sse.py`

---

## Contributing

Issues, hardware test reports (especially Win95 / Win98 / NT4 / Pentium II rigs), and pull requests targeting **`nightly`** are welcome!

Please read [AGENTS.md](AGENTS.md) and [contributing.md](contributing.md) before opening a PR:
- **Strict C89** in `.c` files (`js/src/`, `nsprpub/`, `modules/`): declarations at top of block, `/* ... */` comments, no `<stdint.h>`/`<stdbool.h>`.
- **Strict VC6-safe C++98** in `.cpp`/`.h` files: no C++11 (`auto`, `nullptr`, lambdas, range-`for`, `override`), space nested templates (`> >`), no sibling `for (PRInt32 i = ...)` redeclarations in the same scope, and keep single string literals ≤ 2,048 bytes.
- **Win95 API floor:** guard POSIX code with `#ifdef XP_UNIX`; never call Win2000+/Vista+ Win32 APIs unconditionally.
- **Spec-level fixes only:** no site-specific hacks; include automated tests under `rzTests/` with a per-test sidecar in `rzTests/expectations/<test>.json`.
- **Tri-license compatibility:** contributions must be compatible with MPL 1.1 / GPL 2.0 / LGPL 2.1.

---

## Credits

- Original Mozilla / SeaMonkey / Gecko 1.8.1 contributors
- Upstream RetroZilla created by [rn10950](https://github.com/rn10950/RetroZilla) ([original RetroZilla website](https://rn10950.github.io/RetroZillaWeb/))
