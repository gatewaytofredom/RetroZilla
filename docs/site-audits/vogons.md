# Site audit: vogons.org

Date: 2026-12-09. Card 277. Build: `obj-linux-release/dist/bin/retrozilla` (Linux, GTK2, headless).
Method: `xvfb-run -a -s "-screen 0 1280x1024x24"`, throwaway HOME per URL under `/tmp/rz-audit-vogons/home-<n>`
with `prof/user.js` (`javascript.options.showInConsole`, `javascript.options.strict`,
`browser.dom.window.dump.enabled`), launched via `run-mozilla.sh ... -no-remote -profile <HOME>/prof <url>`.
Every run was wrapped in `timeout` and in an RSS watchdog (`rzguard.sh`, SIGKILL of the process group above
1.5 GB). Artifacts (outside repo): `/tmp/rz-audit-vogons/` (`<n>-top.png`, `<n>-bottom.png`, `<n>-end.png`,
`<n>.log` raw stdout/stderr, `<n>.rss.txt` RSS samples, `hdr-*.txt` and `body-*.html` raw HTTP data,
`style.css`, `all.js`, `head.js` copies of the site theme, `run.sh` harness).
Other RetroZilla instances from parallel audits were running on the machine, so the RSS sampler
selects only the `retrozilla-bin` pid whose command line contains this run's profile path.
A first attempt summed all `retrozilla-bin` processes and was discarded.

## Summary

The site is alive (HTTP/2 200 on all three URLs, nginx, HSTS, no redirect loop; plain http also answers
200). All three URLs load over TLS in RetroZilla ("Done", lock icon, no TLS error), none crashed or hung, none
blank. The pages are heavily modern CSS (127 `display:flex` rules, 14 `inline-flex`, data-URI
`border-image`, `clip`-based screen-reader hiding, icon and text web fonts, an inline SVG logo), so the
layout is degraded but usable: forum names, topic titles, counts, authors and dates are readable and links
work. Visual defects are listed below.

Memory: no growth was reproduced. Each page settled at about 66 to 71 MB RSS within 10 s of launch
and stayed flat for 100 s (see tables). The 3.7 GB growth the user saw over 15 min was NOT reproduced by a
cold, idle, 100 s load of these three pages. That does not rule out a leak (see "Memory" section).

## Window size note

Default window is 610x450 (`-width/-height` ignored). The harness did `xdotool windowsize` to 1024x768 (no
window manager) and pressed F5 so the page re-laid out; `xwininfo` confirmed 1024x768 for every run
(`<n>.size.txt`). Screenshots are of the 1280x1024 Xvfb root, window at 0,0.

## Network evidence (curl, system TLS)

```
GET https://www.vogons.org/                 -> 200 text/html, 80140 bytes, HTTP/2, 3 Set-Cookie (jeltz_u, jeltz_k, jeltz_sid; secure, HttpOnly)
GET https://www.vogons.org/viewforum.php?f=46 -> 200, 83839 bytes
GET https://www.vogons.org/viewforum.php?f=61 -> 200, 83602 bytes
GET http://www.vogons.org/                  -> 200 (no forced redirect in the probe)
```
Page assets: one stylesheet `styles/vogons199x/theme/stylesheet.css` (320 KB, 1 @media-heavy file,
~590 `@media screen and (min-width: 0)` blocks), `head.min.js` (1.2 KB, sync) and `all.min.js` (126 KB,
`defer`). No third-party ad or analytics script tags were found in the three HTML bodies.

## Per-URL results

Common to all three: process stayed alive until the harness stopped it (no crash, no exit code before
that). The only non-blank lines in each `*.log` are 10 repeated pairs of
`Gdk-CRITICAL: IA__gdk_window_get_visual: assertion 'GDK_IS_WINDOW (window)' failed` /
`IA__gdk_x11_visual_get_xvisual: assertion 'visual != NULL' failed` (timestamps line up with the window
resize and F5, so they are probably a harness side effect of resizing a window without a WM, not a site
problem; unconfirmed), plus `retrozilla-bin: Fatal IO error 11 ... on X server` at teardown (Xvfb exiting,
noise). No JS error, JS strict warning, CSS parse or network error line appeared, even with
`showInConsole` on. Caveat: absence of log lines is weak evidence that `all.min.js` executed correctly;
it was not checked whether the script ran at all.

### 1. https://www.vogons.org/ (board index)

- Outcome: loaded and rendered, degraded layout. Title in tab shows "Done". Window 1024x768.
- Visible: forum tables (DOS Games/Apps, Windows Games/Apps, PC Emulation, ... dgVoodoo General) with
  topic and post counts, "Newest post" cells, "Who's online?" block, footer licence text and
  Terms/Privacy/Contact links. Blue theme with dotted-pattern alternating rows.
- Issues:
  1. The top header is garbled: the logo area is empty (inline SVG logo `viewBox 0 0 244 80` not visible) and a
     single line of overlapping black-highlighted text reads `dgVoodooeationranoid Androidr`, which is the
     screen-reader-only text (`.sr`, `.old-or-sr`: `clip: rect(0 0 0 0); height:1px; width:1px; overflow:hidden;
     white-space:nowrap; position:absolute`) of several headings painted on top of each other instead of being
     hidden. Column headers "Topics / Posts / Newest post" are also drawn as white-on-black text.
  2. Icon-font glyphs (`vogons-icon`, `icons.woff2`) render as hex-code boxes ("E908", "E902", "E911", "E91C",
     "E92C"): Gecko 1.8.1 has no `@font-face`, so the PUA codepoints show the last-resort glyph box.
     This replaces the nav icons, forum icons, "Administrators" and "Global moderators" legend icons.
  3. Body text falls back to system fonts (Merriweather Sans and IBM Plex Mono web fonts unsupported); the
     mono fallback is fine, readable.
  4. Some "Newest post" cells are clipped at the right edge (long topic titles cut off, `Re: Mechwarrior 2
     Decomp/Recom`) with no wrapping.
  5. Large empty bands at the top and between sections, probably collapsed flex or absolutely positioned boxes.
  6. `border-image` data-URI dotted frames mostly draw as plain thin lines or are missing (stray circles and
     vertical bars near the legend and footer).
- Footer reached (End key); footer text readable, boxed.

### 2. https://www.vogons.org/viewforum.php?f=46 (General Old Hardware)

- Outcome: loaded and rendered, degraded. Same header garble as the index (`Topicscements`: concatenated sr
  text), same icon boxes (E908/E902/E912/E918 beside the title and next to each topic row, "E1 6" tiny boxes).
- Visible: breadcrumb `C:\ Marvin, the Paranoid Android >`, large "General Old Hardware" title, pager showing
  "2  1459" (page count and topic count, the labels are hidden or iconised), sticky and normal topic rows with
  Replies / Views / Newest post, author and date. Counts, titles and links are readable and correct.
- Issues: items 1, 2, 4, 6 above. The pager and "Active topics" pill are present but the control labels
  are lost in the icon-font loss, so page navigation is hard to identify.

### 3. https://www.vogons.org/viewforum.php?f=61 (Software)

- Outcome: same as f=46. "Software" heading, 180 topics, topic rows including sticky "VOGONS Wiki reference"
  and "VOGONS Driver Library", normal rows "Retro OSes for retro computers" etc. Same header garble and icon
  boxes. No page-specific problems.

## Memory: RSS-vs-time (retrozilla-bin only, MB, sampled every ~2 s; table shows 10 s steps)

Timeline events: browser launch t=0, page load done by about t=10, window resize at t=12..16, F5 reload at
t=16, screenshot at t=30, End/Home scroll at t=30..32, idle after that to t=100. t=0 is the sh wrapper only
(about 37 MB). Growth rule for extending to 180 s (RSS >30% above t=30 value) never triggered.

| t (s) | home (MB) | f=46 (MB) | f=61 (MB) |
| ----: | --------: | --------: | --------: |
|     0 |        36 |        38 |        37 |
|    10 |        68 |        66 |        66 |
|    20 |        69 |        66 |        66 |
|    30 |        69 |        66 |        66 |
|    40 |        69 |        66 |        66 |
|    50 |        69 |        66 |        66 |
|    60 |        69 |        66 |        66 |
|    70 |        69 |        66 |        66 |
|    80 |        69 |        66 |        66 |
|    90 |        69 |        66 |        66 |
|   100 |        69 |        66 |        66 |

Peak RSS: home 71.0 MB, f=46 68.0 MB, f=61 68.0 MB (the F5 reload adds about 2 to 3 MB, then flat).
Growth rate after load: about 0 MB/min on all three. No watchdog kill (all runs ended via harness, rc 1 from
the `kill`), no run exceeded 75 MB.

Interpretation for card 286 (preview only, not the investigation): a static forum index and two forum
listings do not leak or grow in 100 s with JS enabled and no interaction. The user's 3.7 GB session therefore
needs something this probe did not do: a long (15 min) idle, a long thread page (`viewtopic.php`), a logged-in
session, or a page that polls (phpBB "who is online" auto-refresh, notifications `fetch/XHR` timers in
`all.min.js`), or image-heavy posts. Another candidate is a slow leak of about 0.2 MB/min that 100 s could not
resolve. Recommended next steps are in the follow-ups.

## Root-cause hypotheses (unconfirmed)

1. `.sr`/`old-or-sr` hiding fails: `clip: rect(0 0 0 0)` plus `overflow:hidden` on a 1x1 absolutely positioned
   box is not clipping the inline text, so all sr text paints at the same spot. Needs a minimal reduced test
   case; check whether `clip` is applied to abs-pos boxes in `layout/generic/` and whether `white-space:nowrap`
   with `width:1px; overflow:hidden` overflows. The `@media screen and (min-width: 0)` wrappers could also be
   parsed wrongly (min-width: 0 without a unit); verify whether the rules inside apply at all.
2. Inline `<svg>` in `<h1>` logo does not paint (or paints with 0 size): check inline SVG support in HTML in
   this build (`layout/svg/`), `viewBox` plus `width/height` attributes without CSS size, `desc id` inside.
3. Icon font: expected, no `@font-face` support in Gecko 1.8.1. Not fixable cheaply; would need a feature card
   (web font loading) or a fallback mapping of this specific PUA range to ASCII/Unicode glyphs.
4. Long title cells clipping: flex children with `min-width:0` or `overflow:hidden` and no wrap; check flex
   item shrink and text overflow handling.

## Recommended follow-up backlog cards

- F1 (layout, P1): reduce and fix visually-hidden `clip: rect(0 0 0 0)` text (`.sr` pattern) painting on
  top of each other; very common idiom, affects many sites. Add an `rzTests` reftest-style case.
- F2 (layout/svg, P2): inline `<svg>` logo with only `viewBox` and attribute size not painting inside an `<a>`
  in a flex container; add a minimal repro.
- F3 (css, P3): verify `@media screen and (min-width: 0) and (max-width: ...)` unitless-zero and
  `rem` media-query lengths are parsed and applied.
- F4 (layout/flex, P3): clipped "Newest post" column and large empty bands in the VOGONS flex tables.
- F5 (gfx/fonts, P3): web font (`@font-face`, woff/woff2) support or icon-PUA fallback; low priority.
- F6 (card 286 follow-up, P1): extend the leak investigation to `viewtopic.php` (a long thread, for example a
  popular sticky from f=46), 10+ minute idle with RSS sampled every 5 s, with `javascript.enabled=false`
  and images off as isolation controls. This audit's cold 100 s run shows no growth, so growth is not
  inherent to the index or forum list pages.
- F7 (scripts, P3): `scripts/site_scoreboard.py` should sample RSS of its own pid per URL (as `run.sh` here
  does) and flag growth, to catch this class automatically.

## Reachability

Not dead or blocked: reachable on both http and https, content live (topics dated up to 2026-12-09).
