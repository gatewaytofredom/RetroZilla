# Site audit: theretroweb.com (card 271)

Date: 2026-12-09. Build: obj-linux-release (Linux GTK2, headless Xvfb), throwaway HOME,
profile with user.js (showInConsole, strict, dump enabled) via scripts/site_scoreboard.py
(`--wait 30`, own sites file). Artifacts: /tmp/rz-audit-theretroweb/out/20261209-103919/
(screenshots, per-URL logs, results.json).

Browser window actually measured at about 610x450 (screenshots are 1024x768 root, window
in the top-left); -width/-height not honored, so the site served its narrow/mobile layout.

## Network context (confirmed)

- DNS resolves and the host is reachable; the site is NOT dead.
- Plain `curl` from this machine gets Cloudflare responses: `/` returned a 200 with a
  Cloudflare "Sorry, you have been blocked" page (title "Attention Required! | Cloudflare"),
  and `/motherboards/` etc. returned a 301 to the slash-less URL then HTTP 520.
  So the Cloudflare WAF blocks some client fingerprints from this IP.
- RetroZilla itself was NOT blocked: it received the real site HTML for all four URLs
  (no challenge page visible in any screenshot). The `curl` block is therefore a curl
  fingerprint/UA effect, not a reachability problem. Note: the site may block RetroZilla
  from other IPs or later; this is a live external dependency.

## Per-URL results

Common to all four: process stayed alive for the whole 30 s window (no crash, exit code
none, no hang of the UI), 0 JS errors counted, no TLS errors. The status bar still read
"Transferring data from ..." at 30 s in every shot, so page load never completed (likely
a long-polling/slow third-party resource or an image/script from static.cloudflare/CDN
that never finishes; hypothesis only, not confirmed). The log contains only repeated GTK
noise (`Gdk-CRITICAL ... gdk_window_get_visual: assertion 'GDK_IS_WINDOW (window)' failed`
and `gdk_x11_visual_get_xvisual: assertion 'visual != NULL' failed`), identical to
unrelated sites, so not site-specific. The home page log was empty (0 lines).

| URL | Outcome | Notes |
| --- | --- | --- |
| https://theretroweb.com/ | Degraded layout | Header "The Retro Web" renders. Left nav drawer (Motherboards, Expansion cards, Chips, Chipsets, Drivers & software, Hard drives, Optical drives) is drawn on top of the page content instead of hidden/off-canvas: nav icons overlap "Quick search" heading and search form, nav labels are faint white-on-white. A stray ASCII-art style block banner appears ("_ _" glyph blocks, black rectangles) under the header. Search button renders as a thick black rounded box. Keyword help text is clipped at left. |
| https://theretroweb.com/motherboards/ | Degraded layout | Redirects (301) to /motherboards. Same overlaid nav drawer covers breadcrumb (Home > Motherboards) and "Search for a motherboard" heading; the "Type to select a manufacturer" combo box is partly covered by nav icons (hard drive icon over the label "Manufacturer"). Only the first form field is visible in the 450 px viewport. |
| https://theretroweb.com/chipsets/ | Degraded layout | Same as above with "Search for chipsets"; black block glyphs also appear in the header region. |
| https://theretroweb.com/expansioncards/ | Degraded layout | Same as above with "Search for expansion cards"; breadcrumb wraps to two lines. |

## Visual / usability issues

1. Off-canvas navigation sidebar is not off-canvas: it overlaps main content on all pages,
   making the site largely unusable (nav items collide with content, text unreadable).
2. Black block glyph row near the header (ASCII-art style text rendered as solid blocks),
   likely a font or `background-clip`/`mix-blend`/CSS filter fallback or a missing web font
   glyph set.
3. Buttons and inputs get heavy black borders / rounded boxes (Search button), suggesting
   unsupported CSS (e.g. `appearance`, custom properties, `border-radius` with shorthand,
   `box-shadow`) falling back incorrectly.
4. Page never reaches "Done" (status bar stuck on "Transferring data" at 30 s).
5. Not tested beyond first viewport (no interaction, no scrolling).

## Root-cause hypotheses

- Nav overlay: the drawer is probably hidden with `transform: translateX(-100%)`,
  `position: fixed/sticky` plus transition, or CSS custom properties / `:has()`/checkbox
  hack that Gecko 1.8.1 does not support. Needs DOM/CSS inspection of the live page.
- Block glyph row: probably a web font (WOFF/WOFF2) or `font-display` path not loaded;
  note WOFF2 is unsupported in Gecko 1.8.1.
- Perpetual loading: possible long-lived request (analytics, lazy-loaded images, TLS
  session issue with a CDN host). Capturing a network log would confirm.
- Possible SPA (JS-rendered content) with scripts partially failing silently, since strict
  JS error logging produced 0 lines (errors may not reach the log in this build).

## Recommended follow-up backlog cards

1. layout: off-canvas/fixed nav drawer overlapping content (reproduce with a reduced test
   page: `position:fixed; transform:translateX(-100%)` or `left:-Npx` plus transitions).
2. webcompat: perpetual "Transferring data" on theretroweb.com; capture request list
   (which URL never finishes) and fix or document.
3. css/fonts: block-glyph header row; identify the font/CSS feature involved.
4. css: form control styling (Search button black rounded box, select combo).
5. scripts: make site_scoreboard.py record window geometry and status bar text so
   "still loading" is distinguishable from "loaded"; also enlarge the actual window.
6. Re-audit with a taller window and scrolling to cover below-the-fold content and a real
   board detail page (manual/jumper/BIOS downloads), which this audit did not reach.

## Card disposition

Site is reachable and renders (degraded); no crash, no hang of the browser, no TLS error.
Card should NOT go to blocked.
