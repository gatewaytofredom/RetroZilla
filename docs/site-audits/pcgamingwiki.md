# Site audit: pcgamingwiki.com

Card: 275. Date: 2026-12-09. Build: obj-linux-release (Linux GTK2), headless under Xvfb.
Artifacts (outside repo): /tmp/rz-audit-pcgamingwiki/ (screenshots `*-a.png` at 12 s,
`*-b.png` after resize and F5, raw logs `*.log`, window metadata `*.meta`, CPU/RSS sample `home-cpu.ps`).

## Method

- One URL at a time, fresh throwaway HOME and profile under /tmp, `user.js` seeded like
  scripts/site_scoreboard.py (showInConsole, strict, window.dump), run through a
  1.5 GB RSS watchdog and an outer timeout, `xvfb-run -a` with a 1280x1024 screen.
- Window defaulted to 610x450 (confirmed with `xdotool getwindowgeometry`). Then
  `xdotool windowsize 1024 768` followed by F5. The resize took effect in the X
  window for all three URLs, but only the two wiki article pages re-laid out and
  repainted at 1024x768. The Home page stayed at the stale 610x450 layout (see below).
- No crash, no memory-guard kill (guard never fired; Home RSS was flat at about 140 MB
  over 30 s), no TLS error. The log files contain only the shutdown messages from
  my own teardown (`Fatal IO error ... on X server`, `Terminated`); the browser
  emitted no JS, CSS or network errors to stdout/stderr, so no console errors could be
  recorded (either the site is clean or error reporting does not reach stdout in this build;
  not determined).
- The site is alive and reachable over HTTPS. No Cloudflare challenge was seen
  (real page content rendered).

## Per-URL results

### https://www.pcgamingwiki.com/wiki/Home

- Outcome: DEGRADED layout, and the page never finished loading. Status bar stuck
  at "Transferring data from discord.co..." with the progress bar at about 60% for the
  whole 40+ s observation window; the throbber never settled. Process was idle (2 to 8%
  CPU, RSS 140 MB), so it is a stalled load, not a busy-loop.
- Window: 610x450 mobile layout. After `windowsize` + F5 the X window grew to
  1024x768 (grey fill) but the content did not re-layout or repaint, so this URL has
  no desktop-size evidence.
- Visual issues:
  - Site logo area renders as an empty dark bar in the first paint; in a later frame it
    shows as two white parallelogram blocks (logo image/SVG not painted, only its
    clip/shape).
  - Navigation menu items (Explore, Editing, Community, About, Tools, Log in) are drawn as
    a stacked list that overlaps the orange "Anonymous edits have been disabled" banner and
    the blue hero text, with 1 px rules cutting through the text. Looks like an
    off-canvas mobile menu that should be hidden (or positioned) is in-flow and
    mispositioned.
  - Hero search box is a solid white rounded rectangle with a thick black border and no
    visible input text or button.
  - The banner text is clipped at the right edge ("create ar").
  - Gamesplanet deals text renders fine.
- Hypotheses: (a) a pending discord.com request (widget/embed) never completes or its
  TLS/HTTP session stalls, leaving the document in loading state; (b) resize/F5 does not
  reflow while the load is in progress, which would be a separate reflow-while-loading
  bug; (c) overlapping menu is a CSS positioning issue (absolute/fixed/transform or
  `display` toggled by JS media-query logic) at narrow width.

### https://www.pcgamingwiki.com/wiki/Half-Life

- Outcome: OK content, degraded styling. Status "Done". Article text, title, tabs
  (Page, Discussion, Read, View source, View history) and the orange anonymous-edit
  banner render. Page is readable at 1024x768.
- Visual issues:
  - A large empty light-blue block (about 1024x265 px) sits between the header and the
    orange banner. Likely an unfilled ad container or a min-height placeholder; pushes the
    article below the fold.
  - Logo painted as two white parallelogram shapes instead of the PCGamingWiki logo.
  - The search field shows a tiled pattern of small circles (about 130x30 px) instead of a
    clean input; it appears to be a mis-sized background image or SVG pattern.
  - Warnings box and body text wrap at about 700 px width, leaving the right third of the
    window empty (infobox/sidebar column is not visible in the viewport, may be further
    down).
- Top nav (Explore, Editing, Community, About, Tools, Log in) is usable here, with
  dropdown caret glyphs.

### https://www.pcgamingwiki.com/wiki/Doom

- Outcome: OK content, degraded styling; identical shell to Half-Life. Redirected from
  `Doom` to `Doom (1993)` correctly (shown as "Redirected from Doom"). Status "Done".
- Same issues: empty light-blue block above the content, white-shape logo, circle-pattern
  search field. Body text and inline links (singleplayer, FPS, shooter) render correctly.

## Cross-cutting findings

1. Logo SVG/image not painted (white parallelograms) on all three pages.
2. Search input background shows a repeated circle pattern (Half-Life, Doom) or a heavy
   black-bordered white blob (Home at 610 px).
3. Empty light-blue slab at top of article pages (ad slot or min-height container).
4. Home page load never completes (stalled discord.com transfer) and the window does not
   re-layout after resize while loading.
5. Window default 610x450 triggers the mobile layout with an overlapping nav; confirms
   the earlier audits' note. `xdotool windowsize` + F5 works for fully-loaded pages only.

## Recommended follow-up backlog cards

- layout/gfx: SVG logo (header `<img src=*.svg>` or inline SVG) renders as white shapes;
  reduce with a local copy of the PCGW logo SVG and fix the paint path.
- layout/style: input with SVG or pattern background-image paints as tiled circles
  (search box); minimal reftest.
- layout/style: mobile off-canvas menu overlaps content at 610 px width (positioning of
  hidden nav list); also check why the hero search box paints as a solid white blob.
- netwerk/necko: investigate stalled discord.com (widget) transfer keeping the Home
  document in loading state; capture with `NSPR_LOG_MODULES=nsHttp:5,nsSocketTransport:5`
  and check TLS handshake to discord.com.
- widget/webshell: reflow and repaint after external X resize while a load is in flight;
  separately, honor `-width/-height` or default window size so audits can run at desktop
  size.
- Tooling: make scripts/site_scoreboard.py resize via xdotool and F5, and surface JS
  console errors (none were captured in this audit).

The site is alive; this card does not need to move to blocked.
