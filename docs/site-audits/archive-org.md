# Site audit: archive.org (card 262)

Date: 2026-12-09. Build: `obj-linux-release/dist/bin/retrozilla` (UA token `RetroZilla/2.3 SeaMonkey/1.1.19 Firefox/2.0.20`).
Method: `scripts/site_scoreboard.py --sites <file in /tmp> --wait 45` under `xvfb-run -a`, throwaway HOME and profile per URL
(user.js with showInConsole/strict), all artifacts in `/tmp/rz-audit-archive-org/` (not in repo).
Network check: `curl` reached archive.org (207.241.224.2, HTTP 200, TLS 1.3, nginx/1.26.3). The site is alive and reachable; it is not blocked.

## Summary

| URL | Load outcome | Exit | JS errors logged | Notes |
| :-- | :-- | :-- | :-- | :-- |
| https://archive.org/ | BLANK viewport (page "Done", lock icon shown) | none (alive) | 0 | scoreboard tagged OK only because browser chrome gives non-zero coverage |
| https://archive.org/details/software | BLANK viewport | none | 0 | byte-identical screenshot to home |
| https://archive.org/details/classicpcgames | BLANK viewport | none | 0 | byte-identical screenshot to home |
| https://archive.org/search?query=windows+98+drivers | BLANK viewport | none | 0 | byte-identical screenshot to home |

No crashes, no hangs, no timeouts, no TLS errors, no redirect loops. Load settled in about 6.2 s (the scoreboard stability proxy) for every URL.
All four screenshots have the same md5 (`cbfa7f19...`); the raw `.log` files are 0 bytes.

IMPORTANT scoreboard caveat: `site_scoreboard.py` reports `OK` with coverage 0.3098 for all four because the coverage metric includes the
browser chrome (menus, toolbar). Viewing the PNGs shows the content area is plain white. These are blank pages, not successes.

## Evidence for each URL

All four URLs return HTTP 200 with the same 2224-byte HTML shell (verified with curl using a RetroZilla-like UA). Only the path differs;
the document body is just `<app-root></app-root>` plus a `<noscript>` message. Content is rendered client-side by a Lit web-component app:

- `<script type="module" crossorigin src="/offshoot_assets/main-....js">` plus eight `<link rel="modulepreload">`
- `<script defer src=".../vendor/lit/polyfill-support.js">` and `webcomponents-loader.js` (webcomponentsjs 2.6.0)
- Content-Security-Policy header with a large `script-src` allowlist (harmless to Gecko 1.8, which ignores CSP).

Screenshots viewed: home and `/details/software` (identical: toolbar, "Done" in the status bar, lock icon, white viewport).
The `classicpcgames` and `search` shots are byte-identical to those, so they were not different on screen.

### https://archive.org/
- Outcome: blank viewport. Title bar/URL bar show the right URL, status "Done", secure lock icon, so TLS to archive.org works.
- Logs: empty. No JS console errors, because `type="module"` scripts are silently ignored (unknown script type), and nothing else runs.
- Visual: nothing rendered. The `<noscript>` text ("Javascript is required...") is not shown either, since scripting is enabled.

### https://archive.org/details/software, /details/classicpcgames, /search?query=windows+98+drivers
- Same shell and same outcome as the home page. The SPA router would pick the route client-side; with no JS bootstrapped, nothing is shown.
- Usability: no navigation, no search box, no download links; the sites is unusable for the stated purpose (finding old drivers, software, coverdiscs).

## Extra controls (to rule out harness issues)
- `file:///tmp/.../c.html` control page rendered correctly ("control" / "hello"), so the harness and screenshotting work.
- `https://news.ycombinator.com/` rendered content (coverage 0.52) in the same run.
- `http://archive.org/` (plain HTTP, no redirect to HTTPS observed) serves the same shell and is also blank (unlock icon). One earlier run of this URL
  produced an entirely black screenshot (window not yet mapped when sampled, while 4 other Xvfb sessions were active); a rerun was a normal blank page.
  Treat the first as a harness timing artefact, not a browser bug (inference, not reproduced).
- `https://archive.org/advancedsearch.php?q=windows+98+drivers&fl[]=identifier&rows=5&output=json`: RetroZilla shows the "does not know how to
  handle application/json" download dialog over a blank page. That is correct legacy behaviour; it does show that the JSON API is reachable over
  TLS, which matters for the workaround below.

## Root-cause hypotheses (inference from the served HTML, not from engine tracing)
1. Primary: the site is a pure client-side ES-module app. Gecko 1.8.1 has no `<script type="module">`, no ES2015+ syntax, no custom elements/shadow DOM
   (webcomponents polyfill requires modern JS features such as `Promise`, `Symbol`, `Map`, classes, `Object.assign`). The bootstrap never executes,
   so `<app-root>` stays empty. This is an engine capability gap, not a layout bug; it will not be fixed by CSS/layout work.
2. Secondary: even with module scripts supported, the bundle (Rolldown/Vite output, Lit 3) is ES2020+ and would fail to parse in SpiderMonkey 1.8.

## Recommended follow-up backlog cards
1. scripts: fix `site_scoreboard.py` classification so a chrome-only frame with a uniform content area is tagged BLANK (crop to the content viewport, or
   subtract the chrome region). Currently every blank SPA is reported OK. (Overlaps card 256; coordinate.)
2. webcompat (investigation): add a log note/console warning when a `<script type="module">` is skipped, so blank SPA pages are diagnosable from logs
   (currently logs are completely empty).
3. webcompat (policy/feature): decide whether to implement `<noscript>`-style fallback for module-only pages (render `<noscript>` when
   `type=module` scripts are present and unsupported). That would at least show the site's own message instead of white; low cost, low value.
4. webcompat (large, likely wontfix): ES module + modern JS transpile path for Lit-based SPAs. Out of scope for a Gecko 1.8.1 target; record as a known limitation.
5. docs/guidance: for retro users, document alternate entry points that are server-rendered and may work: `web.archive.org` playback pages,
   `archive.org/download/<id>/` directory listings, and the `advancedsearch.php` JSON API (needs a JSON handler or `view-source`-style display). These could be
   audited as a separate card.

## Verdict
archive.org is reachable and alive, but all four listed URLs are blank in RetroZilla because they require JS module/web-component support that the engine
does not have. No crashes or hangs. The card is not blocked by network unavailability; the finding is a documented engine-capability limitation.
