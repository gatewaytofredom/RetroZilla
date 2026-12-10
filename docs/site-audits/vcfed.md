# Site audit: forum.vcfed.org

Date: 2026-12-09. Card 279. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-vcfed/` (`run.sh`, `N-8.png`/`N-20.png`/`N-35.png` screenshots, `N.out`/`N.err`
logs, `N.rss`, `N.win`) for URL N = 1, 2, 3 in the order listed below. Every run went through the
RSS watchdog (1.5 GB process-group limit); none tripped it. Window size: resized with xdotool to
1024x768 (xwininfo confirms 1024x768+0+0), then F5. RSS was sampled by the browser's own pid (9
samples per URL).

## Summary

The site is reachable (curl: example.com 200, forum.vcfed.org 200 via CloudFront; no Cloudflare
challenge, no TLS error in RetroZilla). All three URLs load, reach "Done", with no crash, hang or
memory growth. Content is readable, but all pages show the same degraded layout: a very tall dark
site header with a stray white bar and a nested scrolling "Upcoming VCFs" box, no logo and no
primary navigation bar, which pushes real content below the first screen at 1024x768. Verdict: site
is alive and usable (degraded), not a blocked card.

| # | URL | Outcome | Peak RSS |
|---|-----|---------|----------|
| 1 | /index.php | Degraded layout (loads OK, content readable) | 79.5 MB |
| 2 | /index.php?forums/pcs-and-clones-xt-and-early-at-class-machines.57/ | Redirect (301), then degraded layout | 79.5 MB |
| 3 | /index.php?forums/later-pcs-pentium-and-newer.59/ | Redirect (301), then degraded layout | 77.6 MB |

## Card URLs are stale (slug/id mismatch)

XenForo routes by numeric id and 301-redirects when the slug is wrong. The card slugs no longer match
the live ids (verified with curl):

- `forums/pcs-and-clones-xt-and-early-at-class-machines.57/` -> 301 to
  `forums/available-printed-documentation.57/` ("Available Printed Documentation").
- `forums/later-pcs-pentium-and-newer.59/` -> 301 to `forums/handhelds-portables.59/`
  ("Handhelds/Portables").

RetroZilla followed both redirects correctly (no loop). The pages tested are therefore those two
forums, not the PC forums the card names. The intended forums have different ids now; they are
discoverable from the index page but were not separately probed.

## Per-URL results

### 1. https://forum.vcfed.org/index.php

- Outcome: degraded layout. Status bar "Done", title "Vintage Computer Federation Forums -
  RetroZilla". Page chrome loads in about 10 s.
- Logs: stdout empty. stderr contains only repeated GTK noise
  `Gdk-CRITICAL: gdk_window_get_visual: assertion 'GDK_IS_WINDOW (window)' failed` and
  `gdk_x11_visual_get_xvisual: assertion 'visual != NULL' failed` (pairs, repeated, around page
  load; same noise seen in the other two runs). No JavaScript errors or warnings, no CSS or
  network/TLS errors were logged.
- Visual issues (screenshot `1-35.png`):
  - Header occupies roughly 300 px of a 650 px viewport. The "Upcoming VCFs" table sits inside a
    `div style="max-height:125px; overflow-y:auto"` and renders with its own scrollbar, as intended
    by the site, but the surrounding header is a large flat dark block with a lot of empty space.
  - The logo image (`<picture><img width=572 height=58>` in the header) is not visible; the left
    of the header is empty and a small white vertical bar (about 10x35 px) floats at the far left.
  - The XenForo primary nav (`.p-nav`, with Forums / What's new / Members tabs) is not visible.
    Only "New posts" and "Search forums" appear as stacked plain links under the header, each on
    its own row, instead of a horizontal nav strip.
  - Forum list below is styled (blue category header, thread/message counts, last-post column), but
    the node icons are blank placeholders (no icon image in the left of "Announcements") and the
    last-post title is clipped at the card edge without an ellipsis.
  - Right sidebar "Featured content" renders as a card.
- Hypotheses: (a) the header logo and nav are laid out with flexbox/`display:flex` plus `gap` or
  `min-width:0` rules from `app.less` that RetroZilla's flex implementation mishandles, collapsing
  items to zero width or stacking them; (b) `<picture>` with `srcset` 2x candidate may not be
  selecting a source; (c) the white bar could be the off-canvas menu trigger button
  (`.p-nav-menuTrigger`, an icon font glyph via `<i>`), shown because the media-query breakpoint
  chosen at 1024 px viewport width is mis-evaluated (the browser frame is ~1008 px of content).
  These are inferences from page markup and screenshots, not confirmed with a DOM inspection.

### 2. https://forum.vcfed.org/index.php?forums/pcs-and-clones-xt-and-early-at-class-machines.57/

- Outcome: 301 to `forums/available-printed-documentation.57/`, then degraded layout. Done, no
  hang. Peak RSS 79.5 MB.
- Logs: identical GTK-CRITICAL noise only; no JS/CSS/network errors.
- Visual issues (`2-35.png`): same header block as URL 1. Additionally the forum title
  "Available Printed Documentation" overprints the breadcrumb line (breadcrumb text rendered at the
  same position as the H1, producing garbled overlapping text). Pager ("1 2 Next") wraps onto
  two lines, with "Next" on its own row. Thread list rows show "Replies:" / "Views:" labels stacked
  with their values in separate lines (e.g. "Replies:" above "18"), implying the compact
  `structItem-cell` table-like layout is not honoured (likely `display:table-cell` / flex column
  sizing).
- Hypothesis: breadcrumb/H1 overlap suggests a negative margin or absolute positioning with an
  inline-flex container whose height is miscomputed (flex or `float` containment issue).

### 3. https://forum.vcfed.org/index.php?forums/later-pcs-pentium-and-newer.59/

- Outcome: 301 to `forums/handhelds-portables.59/`, then degraded layout. Done, no hang. Peak RSS
  77.6 MB.
- Logs: GTK-CRITICAL noise only (appears at load time only); no JS/CSS/network/TLS errors.
- Visual issues (`3-35.png`): same header block; same breadcrumb/H1 overprint ("Handhelds/Portables"
  title overdrawn on the breadcrumb text). Sub-forum list renders acceptably (names, thread and
  message counts, last post with avatar letter tile), though last-post titles are clipped.

## Crashes, hangs, memory

None. No crash, signal, hang, or watchdog kill. Peak RSS across all runs: 79.5 MB (stable, growth
under 0.5 MB over 35 s). The runs ended by an explicit `pkill` from the harness (wrapper exit 143
is the harness's own SIGTERM, not a browser crash).

## Recommended follow-up backlog cards

1. layout: reduce the XenForo header on forum.vcfed.org to a minimal repro (logo `<picture>`,
   `.p-nav` strip, off-canvas trigger) and fix the root-cause flex/float/media-query bug causing the
   missing logo, missing nav and stray white bar. Add an `rzTests` regression for whichever
   construct is at fault. Highest priority since it affects every XenForo forum.
2. layout: breadcrumb/H1 overprint on XenForo forum-view pages (`.p-body-header` with
   `.p-title`/`.p-breadcrumbs`); reduce and fix the overlap (suspect negative margins or flex
   `align-items`/`order`).
3. layout: XenForo `structItem` list cells (Replies/Views label above value, pager wrapping
   "Next" to its own row); check table-cell / inline-flex shrink-to-fit sizing.
4. layout: `text-overflow: ellipsis` on `.node-extra-title`/last-post links (clipped text without
   ellipsis).
5. widget (low): silence or fix the `Gdk-CRITICAL gdk_window_get_visual` assertion spam seen on every
   page load (not site-specific).
6. docs/kanban: update card 279 targets; the PC forum slugs/ids on the live site changed (ids 57 and
   59 now map to other forums), so future runs should discover URLs from the index page.
