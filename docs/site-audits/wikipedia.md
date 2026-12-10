# Site audit: en.wikipedia.org

Date: 2026-12-09. Card 276. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled, profile created by passing `-profile`).
Artifacts (outside repo): `/tmp/rz-audit-wikipedia/` (`N-24s.png`, `N-32s.png`, `N-36s.png`,
`N.out`/`N.err`, `N.rss`, `run.sh`, `rss.sh`; N = 1 Main_Page, 2 Windows_98, 3 Pentium_II).
Every run was wrapped in the memory watchdog (kill above 1.5 GB RSS) plus `timeout`.

Window size: the window opens at ~610x450 by default, but `xdotool windowsize <win> 1024 768`
followed by F5 worked (xdotool reported Geometry 1024x768 at 0,0). All screenshots are at
1024x768 (viewport about 1008x605). Pages were reloaded after resize, so layouts are the desktop
variant, not mobile.

## Summary

The site is alive and reachable (curl: HTTP/2 200 for Windows_98 and Pentium_II; the browser
completed TLS and rendered all three). All three URLs load and are readable: no crash, no hang, no
blank viewport, no memory kill. This card should NOT go to blocked. Wikipedia is the best-behaved
modern site audited so far; remaining issues are cosmetic layout defects.

Memory: peak RSS of the retrozilla-bin process, sampled every 4 s for 48 s per URL, was about
73 MB (Main_Page 73.0 MB, Windows_98 73.0 MB, Pentium_II 71.7 MB), flat after load. No growth.
(One earlier exploratory run reported 393 MB, but that sampler summed all retrozilla-bin processes
on the host, including other concurrent audits, so it is discarded.)

## Per-URL results

| URL | Outcome | Exit / notes |
| :-- | :-- | :-- |
| https://en.wikipedia.org/wiki/Main_Page | Degraded layout (readable) | Browser killed by us at 48 s; no crash; thumbnails still "Transferring data from thumb.wikimedia.org" at 32 s |
| https://en.wikipedia.org/wiki/Windows_98 | Degraded layout (readable) | Status "Done"; infobox and screenshot image rendered |
| https://en.wikipedia.org/wiki/Pentium_II | Degraded layout (readable) | Status "Done"; infobox with large badge image rendered |

Logs: `.out` is empty for all three. `.err` contains only the shutdown noise
`retrozilla-bin: Fatal IO error 11 on X server` (emitted when xvfb-run tears down the display
after we killed the browser; not a browser crash). No JavaScript error/warning lines, no CSS
warnings, no TLS or network errors appeared in the logs with showInConsole and strict enabled.
Caveat: the console is only dumped to stdout when the browser is configured to do so, so an
empty log is weak evidence that no script ran into errors.

## Visual / usability observations (screenshots viewed)

Common to all three pages (Vector 2022 skin):

1. Header logo is clipped: "WIKIPEDIA" wordmark cut off at right ("WIKIPEDIA" shows as
   "WIKIPEDI" with a partial glyph) and the tagline "25 years of the free encyclop" is truncated.
   Suggests the logo SVG/image container or its `overflow`/`width: auto` sizing is wrong.
2. A horizontal scrollbar is present although the viewport is 1024 wide; the page is wider than the
   viewport. The right-hand "Read / Edit / View history" tabs are cut off at the right edge ("Rea"
   with a stray dotted column of glyphs). The sticky/overflow tabs overflow the content column.
3. Search box is missing from the header (Vector 2022 normally shows a centered search input and
   the account/personal tools). Only "Donate" appears. Likely a feature-detected hidden element
   (`:has()`, `clip-path`, `position: sticky`, flexbox gap or CSS custom properties not supported)
   or a JS-driven chrome that did not initialize.
4. Header sits far above the article with a large empty band; the language button "N languages"
   renders but the TOC hamburger and page tools are minimal. The two-column Main_Page layout is
   fine (featured article / improve-this-article boxes) but the featured-article image area at
   the left of each box is empty (images not loaded yet on Main_Page at the time of screenshot).
5. Windows_98 and Pentium_II: article body, infobox, images and links render correctly; text is
   legible, line wrapping sane. The infobox floats right as intended.
6. Pentium_II shows a padlock icon (protection indicator) correctly positioned.

## Root-cause hypotheses

- Header clipping and search missing: Vector 2022 relies on CSS custom properties, flex layout
  with `gap`, `min()`/`max()`/`clamp()`, `inset`, `:has()`, and `position: sticky`. Gecko 1.8.1
  lacks several of these; the engine may be mis-sizing the logo box and dropping the search
  container. Needs a CSS dump of the header rules to confirm.
- Horizontal overflow: probably the same header/tab container with a width computed from
  unsupported units (`min-width: 0`, `max-width: 100%` inside flex) leaking out of the content
  column.
- Main_Page images late: thumb.wikimedia.org requests were still in flight after 32 s, suggesting
  slow image loading (HTTP/1.1 connection limits, TLS handshakes per host) rather than failure;
  Windows_98 and Pentium_II images did complete.

## Recommended follow-up backlog cards

1. layout: Wikipedia Vector 2022 header: logo clipped, search input missing (bisect which CSS
   construct is dropped; minimal reduced testcase under rzTests).
2. layout: horizontal scrollbar / right-edge overflow of the page tabs ("Read / Edit / View
   history") on Wikipedia article pages.
3. webcompat: image loading latency on Main_Page (thumb.wikimedia.org still transferring after
   30 s); check connection limits and keep-alive over TLS.
4. scripts: audit harness should resize the window with xdotool and reload (documented here) so
   all audits use a desktop-width viewport, and record per-process RSS by HOME match, not by name.

Not found / not applicable: no crashes, hangs, memory growth, redirect loops, or TLS failures.
