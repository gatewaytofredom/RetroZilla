# Site audit: www.philscomputerlab.com

Date: 2026-12-09. Card 272. Build: obj-linux-release/dist/bin/retrozilla (Linux GTK2, headless under Xvfb), throwaway HOME
and profile per URL, user.js seeded by scripts/site_scoreboard.py (showInConsole, strict, dump enabled), 40 s wait per URL.
Artifacts (screenshots, logs, results.json): /tmp/rz-audit-philscomputerlab/run/20261209-103921/. curl headers and HTML
copies: /tmp/rz-audit-philscomputerlab/*.html.

Network: reachable. Site is fronted by Cloudflare (`server: cloudflare`, `cf-ray` headers) but served normal content to curl and to
RetroZilla; no challenge or interstitial was observed. The site is a Weebly-built page (9 "Weebly" references in the home HTML,
22 script tags).

Window size: the browser window is about 610x450 px (the Xvfb root is 1024x768; the window occupies the top-left), leaving a content
area of roughly 595x290 px. Sites therefore serve their mobile/narrow layout (hamburger menu visible on all real pages).

## Summary

| URL | HTTP (curl) | RetroZilla outcome | Exit | JS errors | Load (probe stable) |
| :-- | :-- | :-- | :-- | :-- | :-- |
| https://www.philscomputerlab.com/ | 200 | OK, mobile layout, renders (horizontal scrollbar present) | none (alive until killed) | 0 | ~8.3 s |
| https://www.philscomputerlab.com/windows-98-drivers.html | 404 | OK: site's own 404 page rendered correctly. URL in the card does not exist | none | 0 | ~6.2 s |
| https://www.philscomputerlab.com/dos-benchmark-pack.html | 200 | OK, mobile layout, renders (horizontal scrollbar present) | none | 0 | ~12.7 s |

No crashes, hangs, blank viewports, TLS errors or redirect loops. All three raw logs are 0 bytes (no JS, CSS, TLS or network
warnings). TLS handshake succeeded (padlock in status bar). The site itself is alive; only one card URL is a dead link.

## Per-URL notes

### `/` (home)
- Loads and finishes ("Done"). Header with hamburger icon and centered small-caps "PHILSCOMPUTERLAB.COM" title renders correctly,
  search box with magnifier icon renders, hero image (stacked PCB photos) loads.
- Home HTML is ~236 KB and has a very large nav/link list (hundreds of article links such as /3dfx-voodoo.html,
  /ati-9x-driver-archive.html), which explains the slower stabilization time (~8 s).
- Visual issue: a horizontal scrollbar is shown along the bottom of the viewport on this page and the benchmark page (not on the 404),
  suggesting some element is wider than the ~595 px viewport (possible overflow from the hamburger/off-canvas menu, 100vw sizing, or
  a negative-margin Weebly row). Only the first ~290 px of the page was visible in the screenshot, so deeper content was not assessed.

### `/windows-98-drivers.html`
- The card URL is a 404 on the live server (confirmed by curl: HTTP 404, title "404 - Page Not Found"). RetroZilla rendered
  the Weebly 404 template correctly (large "404", grey card, working-looking "click here" link, no horizontal scrollbar).
- This is a site content issue, not an engine bug. The site's real driver pages are named differently (for example
  /ati-9x-driver-archive.html and /ati-firegl-drivers.html exist in the home page link list). `/windows-98.html` and `/drivers.html`
  also return 404.

### `/dos-benchmark-pack.html`
- Loads, ~12.7 s to stabilize (slowest of the three; HTML is ~251 KB). Header, large "DOS Benchmark Pack" heading (webfont-style
  light sans renders well) and a file attachment block ("dosbench_v1.6.zip" with a "Download File" link and file icon) display correctly.
- Same horizontal scrollbar as the home page. Download link was not clicked (out of scope for a load audit).

## Root-cause hypotheses and follow-ups

1. Horizontal scrollbar on Weebly pages at ~595 px content width. Not confirmed as an engine bug: no scrolling or DOM inspection was done.
   Suggested follow-up: a layout card to diff against a modern browser at 610x450 and check for `overflow-x`/`100vw`/negative margin
   handling in layout/generic (candidate for a reduced rzTests case).
2. Slow settle (8 to 13 s) on ~240 KB Weebly pages with 22 scripts. Likely script/network cost plus large DOM; a profiling card
   could check whether JS shim evaluation or image decode dominates. Low priority since the logs are clean.
3. Window size remains ~610x450 despite the 1024x768 Xvfb screen, so only mobile layouts were exercised (shared finding with prior audits).
   Desktop-width layout of this site is untested.
4. Card hygiene: the target URL /windows-98-drivers.html is dead. Suggest the card's URL list use /ati-9x-driver-archive.html
   (or another valid driver page) in any re-audit.

Card disposition: the site is reachable and not blocked by Cloudflare; this card does not need to go to blocked.
