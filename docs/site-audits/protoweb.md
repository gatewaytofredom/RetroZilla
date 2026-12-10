# Site audit: protoweb.org

Date: 2026-12-09. Card 281. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-protoweb/` (`run.sh`, `run2.sh`, `N-mid.png`/`N-end.png`, `NX-tNN.png`, `N.out`/`N.err`
logs, `N.rss`, `N.win`, `1b.nspr` = nsHttp/nsSocketTransport log). Every run went through the RSS
watchdog (1.5 GB process-group limit); it never tripped. RSS was sampled by the browser's own pid.

## Summary

The site is reachable and alive (curl: example.com 200, protoweb.org 200 over HTTP/2, valid TLS,
LiteSpeed + WordPress/Elementor). RetroZilla completes the TLS handshake (padlock shown) and starts
loading, but on every tested URL the viewport stays **blank white** for the whole observation
window (30 to 60 s) with the status bar stuck on "Transferring data from fonts.goo..." and the
throbber still animating. Nothing is ever painted. No crash, no memory growth (peak RSS about 62.6 MB).
Verdict: site is up; RetroZilla shows a blank viewport / effective load hang. Not a blocked card.

| # | URL | Outcome | Peak RSS |
|---|-----|---------|----------|
| 1 | https://protoweb.org/ | Blank viewport, still loading at 60 s | 62.6 MB |
| 2 | https://protoweb.org/get-started/ (substitute for /guide/) | Blank viewport, still loading at 30 s | 62.4 MB |
| 3 | https://protoweb.org/features/ (substitute for /sites/) | Blank viewport, still loading at 30 s | 62.8 MB |
| 4 | https://protoweb.org/status/ (extra) | Blank viewport, still loading at 30 s | 62.3 MB |

## Card URLs are stale

`https://protoweb.org/sites/` and `https://protoweb.org/guide/` return HTTP 404 (verified with
curl; WordPress 404 page, about 190 KB). The live equivalents linked from the home page nav are
`/get-started/` (the guide) and `/features/`; `/status/` was added as a third live page. All
four return 200.

## Control checks

- `curl https://example.com/` returns 200, so the network is fine.
- A local file page containing only `<link rel=stylesheet href="https://fonts.googleapis.com/css?family=Roboto:400,700">`
  reaches "Done" and renders (`/tmp/rz-audit-protoweb/ctl/fonts.htm`, `2c-end.png`). So HTTPS to
  fonts.googleapis.com works and a single Google Fonts sheet is not by itself the blocker.

## Per-URL results

Window size: the browser opened at 610x450 (xwininfo). `xdotool windowsize` to 1024x768 plus F5
resized the frame to 1024x768 but the content area kept its 610x450 render and stayed blank; later
runs used the default size. Screenshots were viewed: `1-end.png`, `1a-end.png`, `3-end.png`,
`4-end.png` (all identical in layout: full chrome, white viewport, status text above).

### 1. https://protoweb.org/ (blank viewport)

- HTTP/TLS: 200, TLS OK, no certificate dialog. stdout/stderr logs are empty (no JS console lines,
  no CSS parse warnings were emitted before the page stalled). The only stderr text is "Terminated"
  from our own cleanup.
- Network log (`1b.nspr`, first ~15 s): 112 GET requests issued, 43 `HTTP/1.1 200` responses seen.
  The document references about 70 stylesheets (OceanWP, Elementor, Ultimate Member, GiveWP,
  BlogMentor, Essential Addons, etc.), five Google Fonts CSS links (Inter x2, Raleway, Roboto, with
  weights 100 to 900 plus italics, so roughly 40 or more `fonts.gstatic.com` TTF files), and about 25
  external scripts. RetroZilla downloads the web fonts (39 gstatic GETs), which means an
  `@font-face` path exists; the TTFs are fetched eagerly for every declared face.
- Visual: entirely white, no text or layout ever painted; chrome and throbber work.
- Stability note: after about 10 to 30 s several later runs (`1d` to `1k`) saw the browser receive
  SIGTERM ("Terminated" on stderr) while an identical control page survived. The runs of 30 to 60 s
  (`1`, `1a`) lived. The source of the SIGTERM is not established (this machine runs other agents'
  browsers and cleanup scripts; our own cleanup only used SIGKILL on our own profile path). Treat as
  unverified, not as a browser crash: no signal 11/6, no core, no backtrace.
- Hypotheses (not confirmed, ranked):
  1. Render blocking: dozens of `<link rel=stylesheet>` plus Google Fonts sheets must all finish
     before first paint, and the 40 plus TTF downloads for unused weights/italics are fetched
     eagerly. With only a couple of connections per host this serialises into a very long
     blank period. Check `network.http.max-connections-per-server`, pipelining and connection reuse
     for HTTP/2-only servers (RetroZilla speaks HTTP/1.1 to them; confirmed `HTTP/1.1 200`).
  2. A stylesheet or font request that never completes (43 of 112 requests answered in the first
     15 s window; the remaining state at stall time was not captured).
  3. Elementor frontend JS (`frontend.min.js`, `webpack.runtime.min.js`, jQuery) reveals content
     only after script success; Elementor sets `.elementor-invisible`/opacity 0 on animated
     sections, so even a loaded page could look blank if its scripts fail. No JS error was logged,
     so this is a weaker candidate.

### 2. https://protoweb.org/get-started/ (blank viewport)

Same behavior as the home page: 200, blank white viewport, status "Transferring data from
fonts.goo...", throbber active at 30 s, peak RSS 62.4 MB, no stdout/stderr output. Shares the same
WordPress/Elementor head (same plugin CSS and Google Fonts), so the same hypotheses apply.

### 3. https://protoweb.org/features/ (blank viewport)

Same behavior (200, blank, status text unchanged). Page is the largest HTML (317 KB), peak RSS
62.8 MB. Same hypotheses.

### 4. https://protoweb.org/status/ (blank viewport)

Same behavior (200, blank, status text unchanged), peak RSS 62.3 MB.

## Note on the site itself

Protoweb is a time-capsule proxy network for vintage browsers (it serves rebuilt 1990s/2000s sites
over HTTP via its own proxy/DNS). The marketing site audited here is a modern WordPress site; the
retro content lives behind the proxy and is not reachable by loading these URLs directly. The
proxy itself (HTTP-only, DNS or proxy configuration) was not tested.

## Recommended follow-up cards

1. **Blank viewport: modern WordPress/Elementor sites with 60+ render-blocking stylesheets.**
   Capture a full nsHttp log until the load stops and identify which request(s) remain pending
   (compare GET and response counts per host), then fix the stall or add progressive rendering
   (paint before all sheets arrive after a bounded delay). Likely shared with cards 257 (blank
   viewport sites) and 256 (scoreboard blank).
2. **Eager Google Fonts download:** do not download TTFs for `@font-face` rules whose family/weight
   is not used by the matched document, or cap concurrent font fetches and never block first paint
   on them. Add a regression test with a stylesheet declaring 40 faces.
3. **Status text pinned to "Transferring data from fonts.goo...":** investigate whether a font
   request hangs without timeout (add an rzTest with a server that stalls a font response).
4. **Per-host connection limit and HTTP/2-only hosts:** verify the number of parallel HTTP/1.1
   connections used for a 100-resource page and whether keep-alive is reused (see existing
   `rz-net-many-assets-load` test).
5. **Audit tooling:** record and report who sends SIGTERM when multiple agents share the machine;
   `scripts/site_scoreboard.py` should detect "still loading at deadline" separately from "blank".
