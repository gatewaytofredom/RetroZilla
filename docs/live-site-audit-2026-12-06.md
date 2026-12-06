# RetroZilla Live-Site Audit (`nightly` @ `dae80d60`, 2026-12-06)

Visual and technical audit of **18 real-world modern websites** rendered in RetroZilla (`obj-linux-release/dist/bin/retrozilla`, built from `nightly` @ `dae80d60` after Wave 0–C landed 121 cards) under isolated 1280×800 Xvfb displays with throwaway profiles, paired with SpiderMonkey (`xpcshell`) JS parse audits and CSS/HTML inspection.

## Executive Summary

- **Crashes:** **0 / 18** sites crashed (every site survived clean load/timeout — huge stability leap from the 2026-12-05 baseline where 5/15 sites crashed).
- **Rendering cleanly today:** `example.com` (now pixel-perfect including `light-dark(#eee, #222)` & `<2s` load), `news.ycombinator.com`, `docs.python.org/3/` (dark theme + 2-col flex), `www.wikipedia.org` portal, `lobste.rs`, `www.google.com` (basic).
- **Partial / degraded rendering:** `en.wikipedia.org/wiki/Mozilla` (header + ToC render, black-square `mask-image` icons), `developer.mozilla.org` (nav buttons & search pill visible, mostly unstyled), `www.rust-lang.org` (SVG logo alt text, missing `@font-face` / narrow styling), `www.youtube.com` (masthead chrome + black rounded box, main Kevlar JS bundle dies on `/u` RegExp flag).
- **Blank / stalled (engine root causes diagnosed):** `github.com` & `github.com/rn10950/RetroZilla` (stalled reading `github.githubassets.com` + all Rspack/Webpack 5 bundles die on ES6 object method shorthand), `www.bbc.com` (full SSR HTML hidden behind blank fold + computed properties + 8-digit hex + 736 WebP images), `arstechnica.com` (Tailwind `::backdrop` invalidates root CSS vars + computed properties + sibling `const` redeclaration + unsized inline SVGs).
- **External anti-bot walls (not layout bugs):** `stackoverflow.com/questions` (`HTTP 403 Forbidden`), `www.reddit.com` (`shreddit` challenge shell), `old.reddit.com` (redirected logged-out session to modern `"Welcome to Reddit"` shell with `for (let [e, r] of ...)` destructuring).

---

## Site-by-Site Visual & Technical Findings

| # | Site | Crash? | Load State | Visual Result | Root Causes Identified | Tracking Cards |
| :- | :--- | :--- | :--- | :--- | :--- | :--- |
| 1 | `https://example.com/` | No | `Done` (<2s) | **Good** — centered text, `light-dark(#eee,#222)` background | None (`Card 143` fixed the 35s `js_AllocStack` hang; `Card 144` fixed `light-dark()`). `s.js` still reads `document.body.children` | `154` |
| 2 | `https://www.wikipedia.org/` | No | `Done` | **Good** — balanced 10-language layout, banner, search | Central globe SVG/sprite missing; search button wraps on narrow width | `172`, `148` |
| 3 | `https://en.wikipedia.org/wiki/Mozilla` | No | `Done` | **Partial** — readable header & ToC, **two solid black squares** in header, ToC stacks above article | Missing CSS `mask-image`/`-webkit-mask-image` (icons paint solid `currentColor` squares); 24 `<img src="...svg">` tags; missing Grid `grid-template-areas`/`minmax()` | `169`, `172`, `145` |
| 4 | `https://docs.python.org/3/` | No | `Done` | **Good** — crisp dark theme & 2-col flex layout | Top-left shows `"Python logo"` alt text (`<img src="...svg">`) | `172` |
| 5 | `https://lobste.rs/` | No | `Done` | **Good/Partial** — readable stories & tags | Nav links jammed (`"ActiveRecentCommentsSearch"`: CSS logical properties / `gap`); 25 `<details>` `"caches"` menus all expanded open | `167`, `174`, `148` |
| 6 | `https://news.ycombinator.com/` | No | `Done` | **Pixel-perfect** | None | — |
| 7 | `https://old.reddit.com/` | No | `Done` | **Blank/Boxed** — redirected to 337 KB modern `"Welcome to Reddit"` shell | Inline JS fails with `SyntaxError: missing = in destructuring declaration` on `for (let [e, r] of Object.entries(...))`; CSS uses `minmax`, logical props, `@container`, `:has()`, `display: contents` | `162`, `167`, `168`, `170` |
| 8 | `https://www.reddit.com/` | No | `Done` | **Blank** | External `shreddit` anti-bot interstitial | `152` (tag `INTERSTITIAL`) |
| 9 | `https://github.com/` | No | **Hung** (`Read github.githubassets.com` @ 18s) | **Blank white** | (1) All Rspack/Webpack 5 bundles (`core.js`, `marketing-essentials.js`, `landing-pages.js`) fail on line 2–3 with `SyntaxError: missing : after property id` (`__webpack_modules__={549469(e,t,r){...}}` — ES6 object method shorthand); (2) 37 CSS + 2.5 MB JS asset pipeline stall; (3) `inset:`, `@container`, 89 inline `<svg>` + 89 `.webp` | `159`, `177`, `167`, `150`, `170`, `007` |
| 10 | `https://github.com/rn10950/RetroZilla` | No | **Hung** (`Read github.githubassets.com` @ 18s) | **Blank white** | Same as `github.com/` | `159`, `177`, `167`, `150` |
| 11 | `https://developer.mozilla.org/en-US/` | No | `Done` | **Partial** — nav buttons (`HTML`, `CSS`, `JavaScriptJS`, `Web APIs`) & search pill appear, mostly unstyled | (1) All 4 external Rspack bundles (`runtime.js` `c={then(s,e){...}}`, `1216.js` `{31971(r,t,e){...}}`) fail on ES6 object method shorthand; (2) 17 DSD components use `:host { display: contents }` and `:host(:not([loaded], :focus-within))` (missing `display: contents`, functional `:host(...)`, `:not(a, b)` list); (3) CSS `mask-image` & logical props | `159`, `165`, `167`, `168`, `169`, `175` |
| 12 | `https://developer.mozilla.org/en-US/docs/Web/CSS/CSS_flexible_box_layout` | No | `Done` | **Partial** — same unstyled nav header as MDN home | Same as MDN home + Grid `grid-template-areas` / `minmax()` | `159`, `165`, `168`, `175`, `145` |
| 13 | `https://stackoverflow.com/questions` | No | `Done` | **Blank** | Server returns `HTTP 403 Forbidden` (Cloudflare anti-bot block on UA/TLS) | `152` (tag `BLOCKED/403`) |
| 14 | `https://www.youtube.com/` | No | `Done` | **Partial/Shell** — masthead borders + giant black rounded rectangle | (1) First 7 scripts parse `OK`, then `kevlar_base_module` (11,682 lines) dies on line 11,682 with `SyntaxError: invalid flag after regular expression` (`/.../u` RegExp flag); (2) Polymer Shadow DOM (`<ytd-app>`, `<ytd-masthead>`) & unsized `<svg>` | `161`, `175`, `171`, `150` |
| 15 | `https://www.bbc.com/` | No | `Done` | **Blank white** (despite 691 KB SSR HTML with `<main>` & headlines) | (1) `dotcom-bootstrap.js` dies on `{...vendor, [e]: o}` (`SyntaxError: invalid property id` — ES6 computed properties); (2) Fixed `display: grid; visibility: hidden` backdrop (`.gcnTDO`) + 110 unsized inline `<svg>`s push/occlude above-the-fold; (3) `#000000F2` 8-digit hex colors, `place-items`, `display: contents`, `minmax()`, 736 `.webp` images | `160`, `171`, `166`, `167`, `168`, `145`, `007` |
| 16 | `https://www.rust-lang.org/` | No | `Done` | **Partial** — nav links & giant `"Rust"` heading visible, logo missing & sparse styling | (1) 9 `<img src="...svg">` tags show alt text (`"Rust Logo"`); (2) 45 `@font-face` rules (WOFF/WOFF2) skipped (`nsCSSParser.cpp:2244`); (3) Flex wrap/alignment polish | `172`, `173`, `148` |
| 17 | `https://arstechnica.com/` | No | `Done` | **Broken** — single dark gray `<header>` stripe across blank white viewport (despite 40 SSR `<article>`s) | (1) Tailwind root rule `*, ::backdrop, :after, :before { --tw-... }` dropped because `::backdrop` is unknown (plus empty `--tw-pan-x: ;`); (2) `v6.js` dies on `{[me]: we}` (computed properties) & inline JS dies on `redeclaration of const a` across sibling blocks; (3) 132 unsized inline `<svg>`s (`h-[36px] w-[109px]`) + `rotate:`/`scale:`/`display: contents`/`minmax()` | `165`, `160`, `162`, `171`, `168`, `170`, `145` |
| 18 | `https://www.google.com/` | No | `Done` | **Good/Basic** — Google logo + search box render cleanly | Minor horizontal overflow at narrow width | `148` |

---

## High-ROI Swarm Backlog Generated (`159`–`179`)

Every new card in `kanban/01-backlog/` specifies exact `DEPENDS_ON` edges and file-disjoint `OWNS` lanes so a multi-agent swarm can run up to **9 parallel workers immediately** with zero hotspot collisions:

- **JS Parser Lane (`js/src/jsparse.c`):** `159` (ES6 object method shorthand — unblocks GitHub & MDN) → `160` (ES6 computed properties — unblocks BBC & Ars Technica) → `162` (`for-of` destructuring & block `const` — unblocks Old Reddit & Ars Technica).
- **JS RegExp Lane (`js/src/jsregexp.c` + `jsscan.c`):** `161` (ES6/ES2018 RegExp flags `u`/`s`/`y`/`d` — unblocks YouTube Kevlar bundle).
- **JS Builtins Lane (`js/src/jsobj.c` + `jsarray.c` + `jsstr.c`):** `163` (fix remaining Test262 `Object.*` SIGSEGVs) → `164` (`Array.isArray`, `String.trim`/`startsWith`/`endsWith`/`includes`/`pad*`/`replaceAll`, `Array.flat`/`at`, `Object.fromEntries`/`hasOwn`).
- **CSS Style Lane (`layout/style/`):** `165` (`::backdrop`, `:not(a, b)`, empty `--var: ;` — unblocks Tailwind & MDN) → `166` (gradient `UngetToken` bug `[+8-9 flex reftests]` + `#RGBA`/`#RRGGBBAA` + `color-mix()`/`oklch()`) → `167` (logical props + `place-*`) → `145` (CSS Grid `minmax`/areas/`grid-template`) → `168` (`display: contents`) → `169` (`mask-image` — fixes Wikipedia black squares) → `170` (`translate`/`rotate`/`scale` + `dvh`/`svh` + `@container`).
- **Layout / SVG Lane (`layout/svg/` + `layout/generic/`):** `171` (BBC/Ars blank fold: `nsGridContainerFrame` `visibility: hidden` + unsized inline `<svg>` sizing) || `148` (Flexbox multi-line `align-content` & `order`).
- **Image / Font Lanes (`modules/libpr0n/`, `gfx/`):** `172` (SVG-as-image `<img src="...svg">` — fixes Python Docs, Rust-lang, Wikipedia) || `173` (`@font-face` WOFF/TTF loading).
- **Parser / HTML Elements Lane (`parser/htmlparser/` + `content/html/`):** `178` (`run_html_tests.py` fast exit on `DONE` — 60× faster parser tests) → `150` (SVG/MathML foreign content) → `151` (adoption agency & foster parenting) → `174` (`<details>`/`<summary>` — fixes Lobsters/GitHub) → `176` (`<dialog>`).
- **DOM / Shadow DOM Lane (`dom/src/base/shims/`):** `157` (`HTMLElement.innerText`) → `154` (DOM gap sweep: `Element.children`, `closest`, `matches`, `structuredClone`, `queueMicrotask`) → `175` (functional `:host(...)` & Shadow DOM `<link rel="stylesheet">`).
- **Network / Asset Pipeline Lane (`netwerk/` + `nsScriptLoader`):** `177` (GitHub `github.githubassets.com` 37-CSS / large-ESM load stall, `DEPENDS_ON: 159`).
- **Win95 Release Lane (`mozconfig-win32-pentium2.txt`):** `179` (static `-static-libgcc -static-libstdc++` for stock Win95 boot).
