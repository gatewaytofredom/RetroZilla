# Site audit: myabandonware.com

Card: kanban/01-backlog/266-audit-site-myabandonware.txt
Date: 2026-12-09
Build: obj-linux-release/dist/bin/retrozilla (Linux GTK2, headless Xvfb), driven by scripts/site_scoreboard.py
(`--wait 40`, throwaway profile with user.js enabling showInConsole/strict/dump).
Raw evidence (outside repo): /tmp/rz-audit-myabandonware/ (curl.txt, sb.out, latest/results.json,
latest/*.png, latest/*.log, home.html, *.css).

## Network sanity check

The site is alive and reachable. `curl -L` returned HTTP/2 200 for all three URLs from 51.91.94.201 in
about 0.7 s, with no redirects. Server is nginx, TLS with HSTS, Laravel-style XSRF/session cookies, and a
permissive CSP (`unsafe-inline`, `wasm-unsafe-eval`). So this is not a dead-site or blocked-network case.

## Summary table

| URL | Outcome | Settle time | JS errors | Crash/hang |
| :--- | :--- | :--- | :--- | :--- |
| https://www.myabandonware.com/ | Degraded layout (loaded, no blank) | ~6.2 s | 0 logged | none |
| https://www.myabandonware.com/browse/platform/dos/ | Degraded layout | ~6.2 s | 0 logged | none |
| https://www.myabandonware.com/browse/platform/windows/ | Degraded layout | ~17.4 s | 0 logged | none |

No crashes (browser still running at the 40 s deadline, exit null), no TLS errors, no redirect loops, no
blank viewports (coverage 0.44 / 0.75 / 0.75). All three browser logs are 0 bytes, so there are no
console, JS, CSS or TLS messages to report. Absence of JS errors is weak evidence here: the page's JS is
`<script type="module">` (maw-*.js, home-*.js), which Gecko 1.8.1 does not execute, so no script ran at all.
In all three screenshots the status bar still shows a loading progress bar and a hover URL (`/howto/`)
at 40 s, so page load had not fully finished (likely many slow or stalled sub-resources such as the 31
`<picture>`/webp images); the windows page needed 17 s just to stabilize.

Note: the browser window in the screenshots is only about 610x450 px (default window size under this
harness), so the viewport is narrow (~590 px) and some clipping is a consequence of that, not a bug.

## Per-URL findings

### 1. https://www.myabandonware.com/

- Outcome: degraded layout. Screenshot: latest/https---www-myabandonware-com-.png
- Visible: header logo is garbled (the pixel-art "ABANDONWARE" sprite strip repeats/tiles with black
  blocks, "My" script text overlaps it). Top-left decorative image is clipped. A "missing glyph"
  hex box ("E 9 0 1") appears at the right of the header, which is an icon-font codepoint rendered with no
  font (U+E901 style private-use icon).
- The primary nav (Home, Browse games, Favorites, Help) is stacked vertically as plain bold text with no
  purple bar or search box, unlike the DOS/Windows pages, and the big heading "Download abandonware games,
  from 1965..." is placed at left, overlapping the nav item "Browse games" and an image. Content is
  stacked at narrow width with the hero text overlapping the nav. No search field or game
  grid is visible in the first screen. The hero search input and cards below the fold were not reached.
- Usability: nav links are readable and likely clickable, but overlap makes targets ambiguous; search
  (the core feature) is not visible above the fold.

### 2. https://www.myabandonware.com/browse/platform/dos/

- Outcome: degraded layout. Screenshot: latest/https---www-myabandonware-com-browse-platform-dos-.png
- Header block (white strip with garbled sprite logo) and a purple "Search more than 30000 retro games"
  banner render. Inside the banner a white pill "Browse games" and a yellow box with a missing glyph
  ("E 9 1 D") render, but the search input is absent. The nav entries Home / Favorites / Help drop
  out of their container: "Home" overlaps the "E936" glyph box, Favorites/Help sit below the banner in the
  page body, and the H1 "Browse DOS Games" overlaps the Favorites/Help links. Intro paragraph text is
  clipped at the left edge ("out 1996, the years of shareware..."), suggesting a negative
  offset or overflow in a flex/grid container. Game listing grid not visible in first screen.

### 3. https://www.myabandonware.com/browse/platform/windows/

- Outcome: degraded layout, identical structure to the DOS page. Screenshot:
  latest/https---www-myabandonware-com-browse-platform-windows-.png
- Same garbled logo, same icon-font tofu boxes, same overlapping nav/H1 ("Browse Windows Games" over
  Favorites/Help). Slower to settle (17.4 s vs 6.2 s), consistent with a heavier thumbnail list.
- Nothing below the H1 is visible in the first screen, so the game list rendering was not verified.

## Root-cause hypotheses

1. Modern CSS in main-*.css (184 KB, from `curl` of the build asset): about 262 `display:flex`, 17
   `display:grid`, 24 `grid-template*`, 253 `gap:`, 122 `:has()`, 10 `aspect-ratio`, 1 `@container`, and
   nested `&` selectors. Gecko 1.8.1 has no (or only partial, card-dependent) grid/gap/`:has()`/`aspect-ratio`
   support; unsupported declarations or whole rules (a single unparsable selector list drops the whole
   rule) explain the unstyled stacked nav, the lost search box styling and overlapping blocks.
   Needs verification against which of these RetroZilla's layout/style engines already implement.
2. Logo garbling: the header logo looks like a CSS sprite / `background-size`/`image-rendering` image or
   a `<picture>` webp source selection issue. 15 webp references on the home page; if the webp decoder is
   absent the fallback may be used, but the repeating black-blocked strip points at background
   positioning/sizing or an image-decoder problem with an animated/paletted PNG.
3. Icon font tofu (E901, E936, E91D): icon font loaded via `@font-face` (woff2 not supported by this
   engine/FreeType path) or private-use glyphs lacking a fallback. Needs confirmation of the font URL and
   format in the CSS.
4. ES modules: `<script type="module">` is ignored, so all JS-driven UI (search suggestions,
   menu toggles, lazy images) is absent. Pages are server-rendered so basic reading still works.
5. Long load: progress bar not complete at 40 s; possibly slow-to-finish image/HTTP/2-to-1.1 connection
   handling or many parallel requests. Needs a network log (NSPR logging) to confirm.
6. Clipped paragraph text at left edge: possible negative margin / flex shrink bug or `overflow` handling
   issue in layout/generic.

All hypotheses are inferred from screenshots and downloaded assets; not yet confirmed by DOM inspection.

## Recommended follow-up backlog cards

- layout/style: audit which of `:has()`, `gap` on flex/grid, `aspect-ratio`, nested `&`, `@container` are
  handled by RetroZilla; add graceful fallbacks or reduced test cases from myabandonware main CSS
  (reduce the nav/header block into an rzTests reftest).
- layout: fix overlapping stacked nav / H1 and left-edge text clipping in flex containers seen on the browse
  pages (minimal repro from the DOS page header).
- gfx/libpr0n: investigate garbled repeating sprite logo (webp `<picture>` fallback, sprite background
  positioning) on the header.
- fonts: icon-font tofu (U+E901, E936, E91D); determine font format served (woff2?) and decide on
  woff/woff2 support or fallback.
- webcompat: ES-module scripts (`type=module`) are silently ignored; consider `nomodule`/graceful
  detection guidance (probably wontfix, document).
- netwerk: investigate why page load never reaches completion within 40 s (progress bar still active);
  capture NSPR HTTP logs for the browse pages.
- scripts: harness window is ~610x450; consider a larger default window or `-width/-height` in
  site_scoreboard.py so wide layouts are tested faithfully (note: this audit did not edit it).

## Card disposition

The site is live and loadable, so the card should NOT go to blocked. The audit deliverable is complete; the
follow-up cards above are suggestions only.
