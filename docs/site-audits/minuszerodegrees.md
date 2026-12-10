# Site audit: minuszerodegrees.net

Date: 2026-12-09. Card 274. Build: obj-linux-release (Linux). Each URL was loaded in its own
browser under `xvfb-run -a` (screen 1280x1024x24, no window manager) with a throwaway HOME under
`/var/tmp/rz-mzd-home-N`, `-no-remote -profile <HOME>/prof`, and a user.js enabling
`javascript.options.showInConsole`, `javascript.options.strict` and
`browser.dom.window.dump.enabled`. Every run was wrapped in the RSS watchdog (1.5 GB limit) plus
`timeout`. Artifacts (outside the repo): `/tmp/rz-audit-minuszerodegrees/` (`N-a.png` = initial
610x450 window, `N-b.png` = after resize and F5, `N.log` stdout/stderr, `N.win` window geometry
and RSS, `probe.sh` harness).

Window size: the browser window opened at 610x450 (xdotool getwindowgeometry), so the initial
screenshots show the narrow window. `xdotool windowsize <win> 1024 768` followed by `xdotool key
F5` produced a real 1024x768 window with a correct relaid-out page (the `-b` shots). The site
says it is not intended for mobile and does not serve a different layout by width.

## Summary

The site is alive and reachable (curl: HTTP 200, Apache, 38 KB home page, plain HTML 4 style
pages with one external `style/style.css`, no `<script>` tags; `http://` returns 301 to https).
In RetroZilla the home page and a deep technical page rendered cleanly over HTTPS (TLS works).
No crashes, hangs, memory growth or JS/CSS errors: all five runs stayed alive until the harness
killed them, the memory guard never fired. (The RSS value recorded in `N.win` is of the
launcher shell script, not of retrozilla-bin, so it is not a meaningful browser measurement.) The only log line in each run is
`retrozilla-bin: Fatal IO error 11 ... on X server` which is produced when the harness tears down
Xvfb at the end, not a site problem.

IMPORTANT card note: two of the three URLs listed in the card do not exist on the server (HTTP
404 via curl and in the browser). The real URL structure is e.g. `5150/bios/...`,
`5150_5160/cards/5150_5160_cards.htm`. I added two real pages from the home page links as
substitutes. The site is NOT dead, so the card should not move to blocked for reachability.

## Per-URL results

| # | URL | Outcome |
| :-- | :-- | :-- |
| 1 | https://minuszerodegrees.net/ | OK (one minor paint artifact, see below) |
| 2 | https://minuszerodegrees.net/5150/5150.htm | Server 404 page (rendered correctly; URL in card is wrong) |
| 3 | https://minuszerodegrees.net/5160/5160.htm | Server 404 (same as 2; screenshot `3-b.png`, curl 404) |
| 4 | https://minuszerodegrees.net/5150_5160/cards/5150_5160_cards.htm (substitute) | OK |
| 5 | https://minuszerodegrees.net/5150/post/5150%20-%20POST%20-%20Detailed%20breakdown.htm (substitute) | OK |

### 1. Home page

Load: OK, status bar "Done", lock icon shown (TLS fine). Heading, "Manuals" box, model list box,
card grid and logo all render; fixed-colour grey-green background and CSS boxes work. At 610x450
the two-column text/logo layout reflowed sensibly. At 1024x768 (after resize plus F5) layout is
correct.

Visual issue: in `1-b.png` the right edge of the "AUSTRALIAN MADE" logo shows a black wedge and
a duplicated fragment of text ("AUSTRALIAN MAD AU") at x about 965-980. This is stale or
mis-clipped pixels around the image's right edge after the resize-and-reload. Not seen in the
initial 610x450 shot, so it is probably a repaint/invalidation or image-frame clipping bug tied to
window resize (it is not a site bug; the image is a plain `<img>`). Single sample, unconfirmed
whether it also occurs with a native resize without F5.

Logs: no JS, CSS or network errors.

### 2 and 3. /5150/5150.htm and /5160/5160.htm

Server returns 404 with Apache's default body "Not Found ... Additionally, a 404 Not Found error
was encountered while trying to use an ErrorDocument to handle the request." RetroZilla renders
it correctly (black serif text on white, status "Done"). This is the site's real response, not
a RetroZilla fault. Correct pages for these models are linked from the home page (for example
`5150/doco/5150_documentation.htm`, `5150/bios/5150_bios_revisions.htm`,
`5150_5160/cards/5150_5160_cards.htm`).

### 4. Expansion cards page (substitute)

OK. Long link index, horizontal rule, section headings, paragraphs and a bordered image all
render. A horizontal scrollbar appears at 1024 wide (content page width about 1700 px per the
scroll thumb: a large bordered image/table is wider than the viewport). This is probably
the page's own fixed-width media, not a RetroZilla bug; not verified against another browser.
Only the top of the page was captured; the rest of the long page (images, tables) was not
inspected.

### 5. POST detailed breakdown (substitute)

OK. A large styled data table (grey header row, centred step column, bordered cells, coloured
bold note text, internal links) renders correctly, with proper row wrapping. Only the first
screen was captured.

## Root-cause hypotheses and recommended follow-ups

1. Logo edge artifact after resize + reload (home page). Hypothesis: invalidation/clip region
   not recomputed for the image frame (or its container) on a view resize, leaving stale
   pixels; check whether `nsImageFrame` repaint rects use the old width. Suggested card:
   "layout: stale/duplicated pixels at right edge of image after window resize + reload
   (minuszerodegrees.net home logo)", P3, with a reduced test page and a reftest.
2. Harness/tooling: `-width/-height` are still ignored and the window opens at 610x450; this is
   already known from prior audits. `xdotool windowsize` plus F5 is a working workaround and
   could be built into `scripts/site_scoreboard.py` (VIEW_W/VIEW_H are defined but the window is
   not resized). Possible card, P3, if one does not already exist (see card 256).
3. Fix card 274's URL list: `/5150/5150.htm` and `/5160/5160.htm` return 404. Suggested
   replacements: `5150/bios/5150_bios_revisions.htm` and
   `5150_5160/cards/5150_5160_cards.htm`. (I did not edit the card per the task rules.)
4. Coverage gap: the site is a good low-risk smoke target for static HTML 4 + CSS 2 pages
   (tables, borders, large images). Consider adding `https://minuszerodegrees.net/` and the POST
   page to `tests/sites.txt` as a known-good control that would catch table/border regressions.

No JS, CSS, TLS or network follow-ups are needed for this site.
