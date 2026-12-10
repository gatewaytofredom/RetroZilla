# Site audit: betaarchive.com

Date: 2026-12-09. Card 267. Build: obj-linux-release (Linux headless). Method: direct
`timeout 60 run-mozilla.sh retrozilla -no-remote -profile <prof> <url>` under
`xvfb-run -a -s "-screen 0 1280x1024x24"`, throwaway HOME under /var/tmp, user.js seeded like
`scripts/site_scoreboard.py` (showInConsole, strict, dump.enabled). Screenshots at 25 s and 35 s.
Artifacts (outside repo): `/tmp/rz-audit-betaarchive/` (`*-25s.png`, `*-35s.png`, `*.log`,
`curl.txt`, `probe.sh`).

Window size: the Xvfb screen was 1280x1024 but the browser window still opened at about 610x450
(same as prior audits), so the viewport seen is roughly 608x305. Page bottoms were not captured.

## Summary

All three target URLs are gated by a Cloudflare managed challenge ("Just a moment...",
`cf-mitigated: challenge`, HTTP 403) served to every client without a solved challenge, including
plain curl. RetroZilla receives the 403 challenge page over TLS successfully but renders a blank
white viewport with status "Done". The real BetaArchive content (forum, database) was never
reachable, so this audit cannot assess the site's own HTML/CSS. The site is alive, not dead; it is
blocked for this engine by an anti-bot interstitial. Recommended card disposition: blocked
(external anti-bot gate), not a layout pass.

No crashes, no hangs of the browser itself (exit 124 is only my `timeout 60` killing a
still-running, idle browser), no redirect loops, no TLS errors.

## Network evidence

```
GET https://www.betaarchive.com/          -> 403, 4938 bytes, server: cloudflare, cf-mitigated: challenge
GET https://www.betaarchive.com/forum/    -> 403, 4959 bytes, same
GET https://www.betaarchive.com/database/ -> 403, 4974 bytes, same
GET http:// (plain)                       -> 403
curl with Firefox 2 / Win2000 UA          -> 403
body: <title>Just a moment...</title>, "Enable JavaScript and cookies to continue", cType: 'managed'
CSP allows script from https://challenges.cloudflare.com with 'unsafe-eval'; frame-src blob:
TLS (curl): TLSv1.3, CN=betaarchive.com, issuer Google Trust Services WE1; TLS 1.0-only fails
```

## Per-URL results

### https://www.betaarchive.com/
- Outcome: blank viewport (white), status bar "Done", lock icon shown, URL unchanged. Stable
  identical frame at 25 s and 35 s (byte-identical PNGs). Challenge page content never painted.
- Logs: empty (only the `exit=124` marker from my timeout). No JS errors, no dump output, no TLS
  messages. Note the empty log means the challenge script failed silently or never ran.
- Visual: nothing to use; no text, no spinner, no fallback message. Even the static
  "Enable JavaScript and cookies to continue" noscript text did not render.

### https://www.betaarchive.com/forum/
- Outcome: identical to home: blank white viewport, "Done", byte-identical screenshot. Empty log.
  Same Cloudflare 403 challenge (4959 bytes).

### https://www.betaarchive.com/database/
- First run: screenshots were all black (295 byte PNG) at both 25 s and 35 s, empty log, process
  alive until timeout. Most likely a startup race with the Xvfb display / first window mapping, not
  a site issue (not reproduced).
- Rerun: identical to home: blank white viewport, "Done", byte-identical screenshot. Empty log.

## Root-cause hypotheses

1. Anti-bot gate is the primary blocker: Cloudflare managed challenge needs modern JS
   (ES6+, fetch, crypto.subtle, Web Workers via blob:, iframes with cross-origin isolation) that
   Gecko 1.8.1 cannot provide, so it can never pass. Not an engine layout bug.
2. Why blank rather than the noscript/static text: the 403 challenge body may hide content via
   CSS or write it from script; with script failing silently (no console errors captured even with
   showInConsole, which suggests a parse-level failure of a script containing unsupported syntax
   before any error is surfaced, or errors swallowed in the challenge's own handlers), the page
   shows nothing. Unverified; needs a saved copy of the challenge HTML (`curl` body) loaded from
   file:// to see what RetroZilla does with it in isolation.
3. Possible secondary: the page is served with HTTP 403; verify RetroZilla paints bodies of 4xx
   responses normally (it does for other sites, so probably fine).

## Recommended follow-ups

- Move card 267 to `05-blocked/` with this evidence: site is only reachable behind a Cloudflare
  challenge. Revisit only with a mirror, a cached copy, or a pre-solved cookie jar.
- Optional low-priority card (scripts): make `scripts/site_scoreboard.py` tag Cloudflare challenge
  pages (`Just a moment`, `cf-mitigated`, `challenges.cloudflare.com`) as INTERSTITIAL; the current
  markers include "just a moment" only if it reaches the log, which it does not here (empty log).
- Optional card (webcompat): save the challenge body as an rzTest fixture and assert that its
  static noscript text renders (and that script syntax errors are reported to the console), so
  that failed interstitials at least show a readable message instead of a blank viewport.
- Scoreboard/audit tooling card: the browser window ignores the Xvfb screen size (stays about
  610x450); add a `-width/-height` or window-size pref/geometry option so audits can capture
  full viewports.
- Occasional black first frame (database first run): add a wait-for-window-mapped check to audit
  tooling before the first screenshot.
