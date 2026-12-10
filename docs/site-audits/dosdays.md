# Site audit: dosdays.co.uk

Date: 2026-12-09. Card 273. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, profile from `-CreateProfile default`, user.js with showInConsole/strict/dump enabled).
Every run went through the RSS watchdog (limit 1.5 GB, 90 s cap); no run was killed for memory.
Artifacts (outside repo): `/tmp/rz-audit-dosdays/` (`<name>-10s|25s|45s.png`, `<name>.out`, `<name>.err`,
`<name>.wininfo`; names: home, sound, video, hw).

Window size: xwininfo reports the RetroZilla window as 610x450 at 0,0 (the Xvfb screen size is
ignored), so the viewport is about 592x290. Layout observations are for this tiny window.

## Summary

The site is alive and reachable (curl: HTTP/2 200, Apache + PHP 8.2, TLS 1.3 AES-256-GCM, RapidSSL
RSA CA G1 cert for CN=dosdays.co.uk, 56 KB home HTML). RetroZilla loads the home page, the sound
cards page and the hardware index cleanly: TLS works, status bar reaches "Done", no crash, no
hang, no memory growth (watchdog never fired), logs have no JS/CSS errors. Cosmetic issues are
a horizontal scrollbar on all normal pages (nav tab bar wider than the viewport) and a large blank
gap above the heading on the sound cards page.

Important card correction: `https://www.dosdays.co.uk/topics/video_cards.php` does not exist on the
site. The server returns HTTP 404 (1699 byte static error page); `graphics_cards.php` is also 404.
RetroZilla correctly rendered the 404 page. As a substitute representative sub-page I probed
`/dos_hardware_index.php` (linked from the home nav, HTTP 200). The site is not dead, so the card
does not need to go to blocked.

## Network / environment evidence

```
GET /                          -> 200 text/html (PHP/8.2.36, Apache), 56736 bytes
GET /topics/sound_cards.php    -> 200
GET /topics/video_cards.php    -> 404, 1699 bytes (text/html, accept-ranges: bytes)
GET /topics/graphics_cards.php -> 404
TLS: TLSv1.3 TLS_AES_256_GCM_SHA384; issuer RapidSSL TLS RSA CA G1 (DigiCert)
Home page: 3 <script> tags, one stylesheet (/style/style.css), Google Fonts Roboto Condensed
  referenced via <link rel=preload as=font> (not a real stylesheet link), two conflicting
  viewport meta tags. Sub-pages have malformed structure: <head> emitted inside <div id="main">
  after <body>, and a document.write() tooltip div script (dhtmltooltip) in the head.
```

RetroZilla completed the TLS handshake on every page (lock icon shown) despite the modern cert chain.

## Per-URL results

### 1. https://www.dosdays.co.uk/
- Outcome: OK (rendered with minor degradation). Status "Done" at 10 s, 25 s and 45 s; page title
  "DOS Days - RetroZilla"; screenshots identical from 25 s on (stable).
- Logs: stdout only "Document ... loaded successfully"; stderr only a Gtk-Message about the missing
  canberra-gtk-module, plus "Fatal IO error 11 on X server" which is produced when my harness
  tears down Xvfb after killing the browser (not a page fault). No JS, CSS or network errors.
- Visual: header "DOS Days" banner, dark nav bar with rounded tabs (Home highlighted in green,
  Hardware, Software, Games, ...) renders correctly with the web font falling back to a sans face
  for the banner. The Games tab and further tabs are clipped at the right edge, and a horizontal
  scrollbar appears, so the nav is wider than the 592 px viewport (the site declares a
  device-width viewport, which a desktop-style engine ignores). Hero image of an IBM PC loads.
  The rest of the page was not scrolled/captured.
- Hypotheses: nav is a fixed-width/floated tab strip (site CSS has no responsive rules for this
  width); a real engine would also overflow here, so likely not a RetroZilla bug.

### 2. https://www.dosdays.co.uk/topics/sound_cards.php
- Outcome: OK / degraded layout. Status "Done"; title "DOS Days - Sound Cards - RetroZilla".
- Logs: stdout "loaded successfully", stderr only the Xvfb teardown message above. No JS errors even
  though the page runs a document.write tooltip script.
- Visual: header and nav render, but no nav tab is highlighted (Home/Hardware look inactive) and
  there is roughly 100 px of blank white space between the nav bar and the "Sound Cards" heading
  (heading clipped at the bottom of the viewport at 45 s). Same horizontal scrollbar as home.
  The blank gap may be an image/table with a deferred size, or a float/clear issue caused by the
  malformed markup (<head> inside body div); I could not scroll to confirm because screenshots were
  static. Stable between 25 s and 45 s, so it is not a late-loading image.
- Hypothesis: quirks-mode/invalid-DOM handling of the stray <head> inside <div id="main"> differs
  from other engines, or a missing doctype puts the page in quirks mode with margin/clear differences.

### 3. https://www.dosdays.co.uk/topics/video_cards.php (as listed in the card)
- Outcome: HTTP 404 from the server (dead URL on the site, not a browser fault). RetroZilla renders
  the server's "File not found (404 error)" page correctly; title "File Not Found - RetroZilla".
- Logs: stdout "loaded successfully"; stderr contained two Gdk-CRITICAL assertions
  (`gdk_window_get_visual: GDK_IS_WINDOW (window)` and `gdk_x11_visual_get_xvisual: visual != NULL`)
  at 04:47:13, right as the run was being torn down (the same instant as the harness kill, so most
  likely a shutdown ordering issue, not page content). Only seen on this run of four; not reproduced.
- Visual: plain grey 404 page, large heading, vertical scrollbar. Nothing unusual.

### 4. https://www.dosdays.co.uk/dos_hardware_index.php (substitute for the missing page)
- Outcome: OK. Status "Done"; title "DOS Days - Hardware Index - RetroZilla".
- Logs: clean apart from the Xvfb teardown message.
- Visual: nav shows Hardware tab highlighted correctly, "DOS Hardware Index" heading and intro text
  render; the intro paragraph runs past the right edge (clipped, horizontal scrollbar) because the
  content area is wider than the window. Lower index content not captured.

## Crashes, hangs, memory

None. No crash, no hang, no memory-guard kill (guard limit 1.5 GB; processes ended only by my
harness at ~45 s). Exit codes recorded as 1 are from the harness wrapper (Xvfb teardown), not the browser.

## Recommended follow-up cards

1. Fix the card: replace `topics/video_cards.php` with a real sub-page (for example
   `/dos_hardware_index.php` or a `topics/*.php` linked from it) so future audits hit live content.
2. (P3, investigate) sound_cards.php blank gap above the heading and missing active-tab highlight:
   reduce with a saved copy of the page (malformed `<head>` inside `<div id="main">`, no doctype,
   dhtmltooltip document.write script) and compare against another engine; add an rzTests case
   if it is a parser/quirks-mode difference (parser/htmlparser handling of a late <head> and <body>).
3. (P3, low) Gdk-CRITICAL `gdk_window_get_visual` on shutdown after loading a 404 page; try to
   reproduce with repeated runs of an error page and a clean quit (not a kill).
4. (P3, scoreboard) Re-audit with a larger window if/when the 610x450 window-size override
   problem is fixed; mobile-style overflow findings here are window-size artifacts.
