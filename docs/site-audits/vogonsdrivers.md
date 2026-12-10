# Site audit: vogonsdrivers.com

Date: 2026-12-09. Card 270. Build: `obj-linux-release/dist/bin/retrozilla` (Linux, GTK2, headless).
Method: `xvfb-run -a -s "-screen 0 1280x1024x24"`, throwaway HOME per URL with `prof/user.js`
(`javascript.options.showInConsole`, `javascript.options.strict`, `browser.dom.window.dump.enabled`),
launched via `run-mozilla.sh ... -no-remote -profile <HOME>/prof <url>`, every run wrapped in `timeout`.
Artifacts (outside repo): `/tmp/rz-audit-vogonsdrivers/` (`*-v3.png` and `*-v3-bottom.png` are the
1024x768 shots, `*.log` raw stdout/stderr, `curl.txt` raw HTTP headers, `body-*.html` raw bodies,
`driver3.sh` the harness).

## Summary

The site is alive and serves real content (Apache/2.4.71, HTTP 200 for all three targets, no redirect,
`https://` also answers 200 with valid cert per curl). All three URLs render cleanly in RetroZilla:
no crash, no hang, no blank viewport, no TLS error, empty JS/CSS error logs. The site is a
1990s-style table/CSS page with a small JS tree menu (`/js/tree.js`, `/js/tree_tpl.js`), which is
exactly RetroZilla's sweet spot. Only minor cosmetic gaps were found. Do not move the card to blocked.

## Window size note

The default window is 610x450 (the sidebar then crowds the content, the file table clips its
"Category" column and gains a horizontal scrollbar). `-width/-height` and a seeded `localstore.rdf`
were ignored. Using `xdotool windowsize` (no window manager present) to get 1024x768 works, but
the browser does not repaint the whole new window: the old 610x450 region keeps a stale paint on
top of the new content until a reload (F5). Shots in the doc are taken after resize plus F5; actual
window size 1024x768 (confirmed with `xwininfo`). The stale-region artifact is likely a harness
artifact (no WM, no ConfigureNotify-driven invalidate), but see follow-up F3. Page bottom was captured
by clicking in the content area and pressing End.

## Network evidence

```
GET http://vogonsdrivers.com/                  -> 200 text/html, 21992 bytes, Set-Cookie PHPSESSID
GET http://vogonsdrivers.com/index.php?catid=1 -> 200, 22026 bytes
GET http://vogonsdrivers.com/index.php?catid=7 -> 200, 69844 bytes
GET https://vogonsdrivers.com/                 -> 200 (system curl, ssl_verify_result 0)
```
Pages carry `<link rel="canonical" href="https://www.vogonsdrivers.com/">` but do not redirect.
Each page includes `//pagead2.googlesyndication.com/pagead/js/adsbygoogle.js` (async, protocol-relative),
`/vogons.css`, `/js/tree.js`, `/js/tree_tpl.js`, and a GoG banner `images/gog.jpg`.

## Per-URL results

Common to all three: process stayed alive until the harness killed it (no crash, no exit code before
kill). The only log line in every `*.log` is `retrozilla-bin: Fatal IO error 11 ... on X server`, which
is emitted when `xvfb-run` tears down the X server after the harness finishes (shutdown noise, not a
browser fault). No JS error/warning, CSS or network lines even with strict reporting on.

### 1. http://vogonsdrivers.com/

- Outcome: OK (rendered cleanly). Title "VOGONS Vintage Driver Library - RetroZilla".
- Visual (1024x768): heading, description, collapsible category tree with folder/plus icons,
  LOGIN/SNAPSHOT/FAIR USE/DONATE/ABOUT links, "20 newest files" table with alternating row
  shades, size/date/category columns all aligned, centered ~790px content column on a dark blue body,
  footer text with red underlined "NOT" at the bottom. No overlap or clipping at 1024 width.
- Issues: (a) the search `<input type="text" placeholder="Search">` shows an empty box with a red-ish
  border and no hint, because `placeholder` is unsupported in Gecko 1.8.1 (site-side nicety, expected);
  (b) the status bar permanently shows `Home (/index.php?catid=1)`, set by the site's `tree.js`
  (`upstatus`) via `window.status`, and never clears on mouse-out in the captured state (likely
  site behavior, unconfirmed); (c) no ad or banner slot visible: the AdSense script is the
  protocol-relative async one and modern ad JS is not expected to run, so the ad area collapses
  silently; the GoG banner image (`images/gog.jpg`) did not visibly show either (could not confirm
  in the captured region, page header shows no banner).

### 2. http://vogonsdrivers.com/index.php?catid=7 (Creative Labs category)

- Outcome: OK (rendered cleanly), ~69 KB page with a long (~45 rows) file table; scrolls normally.
- Visual: "Current Category: Creative Labs", 4-column table (File/Size/Added/Category) laid out cleanly;
  bold file titles, two-line wrapping of long titles and of "Creative Labs" in the narrow last column
  is correct. Bottom capture (End key) shows the final rows (X-Fi Elite Pro discs), the
  "If something breaks..." notice, and the footer; scrollbar thumb reaches the bottom.
- Issues: same placeholder/status-bar notes as above. At the default 610x450 window the Category column is
  clipped ("Categ", "Creativ") with a horizontal scrollbar, which is table `width` behavior and
  not a bug on a narrow viewport.

### 3. http://vogonsdrivers.com/index.php?catid=1 (Home category)

- Outcome: OK. Identical to URL 1 in content ("We have 131 users, who have contributed 2167 files
  totalling 85.69 GiB", 20 newest files). Rendering matches the home page pixel-for-pixel in the
  captured area. (One earlier run showed the previous URL's content behind the new one; that was a
  harness mistake: killing the `run-mozilla.sh` wrapper PID left the cat7 `retrozilla-bin` alive in
  the same Xvfb. Re-run in its own Xvfb was clean.)

## Root-cause hypotheses and follow-ups

The site itself needs no engine fixes. Worth filing only if the team wants polish:

- F1 (P3, layout/forms): support the HTML5 `placeholder` attribute on text inputs as an opt-in
  RetroZilla web-compat extension (shim or native), so empty search boxes show a hint.
  Test would be an rzTests page asserting placeholder text is painted when empty.
- F2 (P3, webcompat): confirm `window.status` behavior from `tree.js` (status text should reset on
  mouseout; verify `mout` -> `upstatus(true)` clears it). Low priority, likely site behavior.
- F3 (P2, scripts/harness or widget): after a programmatic resize of the top-level window without a
  window manager, only the new area outside the old 610x450 rect repaints; the old region keeps stale
  pixels until reload. Verify with a WM (e.g. `xdotool` under `openbox`) whether this is real; if it
  is, file a GTK2 widget invalidate-on-resize card. Independent of the site.
- F4 (P2, scripts): `scripts/site_scoreboard.py` should be able to start the browser at 1024x768
  (honor `-width/-height` or write `localstore.rdf` persist data correctly, both ignored here) and
  capture the page bottom; this audit only got both via `xdotool`. Also its kill path should reap
  `retrozilla-bin`, not just the `run-mozilla.sh` wrapper (observed survivor within one Xvfb).
- F5 (P3, audit): verify the `images/gog.jpg` banner and AdSense slot rendering with a larger
  headless scroll to the top at 1024x768; the captured top-of-page shots show no banner.

## Verdict

vogonsdrivers.com: reachable, alive, renders correctly. No crashes, hangs, blank pages, TLS or
network errors, and no console errors. Card 270 is complete as an audit (not blocked).
