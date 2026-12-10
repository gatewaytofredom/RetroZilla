# Site audit: discmaster.textfiles.com

Date: 2026-12-09. Card 263. Build: obj-linux-release/dist/bin/retrozilla (Linux GTK2, headless under xvfb-run -a),
throwaway HOME and profile per URL, user.js seeded by scripts/site_scoreboard.py (showInConsole, strict, dump enabled),
40 s wait per URL. Artifacts (screenshots, logs, results.json): /tmp/rz-audit-discmaster/20261209-102918/.

Network: reachable. `curl` confirmed HTTP 200 for `/` and `/search?q=win95`, and a 301 for `/browse` (server nginx, HTTP/2).

## Summary

| URL | Outcome | Exit | JS errors | Load (probe stable) |
| :-- | :-- | :-- | :-- | :-- |
| https://discmaster.textfiles.com/ | OK (clean) | none (browser alive until killed) | 0 | ~6.3 s |
| https://discmaster.textfiles.com/browse | OK as rendered, but content is a server-side error page (site bug, not engine) | none | 0 | ~6.3 s |
| https://discmaster.textfiles.com/search?q=win95 | OK, usable, minor layout clipping | none | 0 | ~6.2 s |

No crashes, hangs, blank viewports, TLS errors or redirect loops. All three raw logs are 0 bytes (no console output, no JS/CSS/network warnings).
TLS handshake succeeded for all three (padlock shown in the status bar).

## Per-URL notes

### `/` (home)
- Renders cleanly: nav bar (home / CD-ROM / disk / FTP / other / search), DISCMASTER logo image, "CLICK HERE TO SEARCH" link with icon,
  small "new" GIF badge, headings with small-caps first letters ("Cookies & Tracking") all display correctly.
- Page is plain HTML, which RetroZilla handles well. No errors in log.

### `/browse`
- The server answers 301 to `/browse/`, which returns a site-generated page: "Error: No item found for request: http://web/browse/".
  Reproduced with `curl -L`, so this is a server/site behaviour (an internal-hostname proxy leak, "http://web"), not a RetroZilla defect.
  The page itself renders correctly (nav bar, heading, text). The working browse entry points are probably `/cd-rom`, `/disk`, `/ftp`, `/other` (linked from the nav bar; not probed as they are outside the card list).
- Redirect followed once, no loop.

### `/search?q=win95`
- Search form (text input, checkboxes, radio buttons, extension/visual/auditory inputs with upload icons, family listbox) renders and looks correct.
  Results header ("100 results shown", pagination "<< prev 1 2 3 ...") and a "Directories (99)" table with two column groups render.
- Layout issue: the results column is wider than the viewport, so a horizontal scrollbar appears and the right-hand table column group and
  the "download all original..." text are clipped. The screenshot window is only about 610x450 px (the scoreboard harness window,
  not the nominal 1024x768 view), so this clipping may be an artifact of the small window rather than an engine bug. Not verified at a larger window.
- Text overlaps slightly in the header strip ("(49..." / "708ms)" / "1 GiB)" stacked in small type next to "100 results shown"); looks like the site's
  floating/inline layout in a narrow space. Likely same cause (narrow window).
- Interactive behaviour (submitting the form, clicking results, listbox scrolling) was not exercised; only static load was tested.

## Root-cause hypotheses

1. Narrow-window clipping in search results: the two-column table/float layout (search panel left, results right) needs more than ~610 px.
   Hypothesis: the harness window is smaller than intended (VIEW_W/VIEW_H = 1024x768 in site_scoreboard.py, but the screenshots show a ~610x450 window).
   Needs a re-probe at true 1024x768 before concluding the layout is wrong.
2. `/browse` error is upstream; no action in the browser.

## Recommended follow-up cards

1. scripts: investigate why site_scoreboard.py screenshots show a ~610x450 browser window instead of 1024x768 (affects every site audit, may cause false "degraded layout" findings).
2. webcompat (low priority, conditional): after (1), re-probe `/search?q=win95` at 1024x768 and, if the results table still overflows or the stats strip overlaps, file a layout card for table/float width computation.
3. audit (optional): probe `/cd-rom`, `/disk`, `/ftp`, `/other` and an interactive search submission, since `/browse` is not a valid entry point.

Site status: alive and reachable; the card does not need to go to blocked.
