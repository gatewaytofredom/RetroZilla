# Site audit: vetusware.com

Date: 2026-12-09. Card 264. Build: obj-linux-release (Linux headless, Xvfb, throwaway HOME,
`scripts/site_scoreboard.py --wait 20`). Artifacts (outside repo): `/tmp/rz-audit-vetusware/`
(`run/20261209-102921/` holds screenshots, logs, results.json; `curl.txt`, `lander.txt` hold raw HTTP captures).

## Summary

The site is effectively dead for this audit's purposes. As of 2026-12-09 every probed URL on
vetusware.com, including the deep category paths, returns the same 114-byte HTML stub that
redirects (via `window.onload`) to `/lander`, which is a GoDaddy domain-parking page (`lander_type=parkweb`,
`Server: openresty`, nameservers `ns53/ns54.domaincontrol.com`, registrar GoDaddy, registered 2004-09-20,
expiry 2027-09-20). The original Vetusware abandonware archive content is no longer served at this
domain. The three target URLs therefore cannot be used to assess the real site; the card should be moved to blocked (site gone/parked),
not closed as a pass.

No crashes, hangs, TLS errors, or redirect loops were observed. TLS handshake and HTTP fetch
succeeded in RetroZilla (status bar "Done", lock icon shown).

## Network evidence

```
GET https://vetusware.com/                          -> 200, 114 bytes
GET https://vetusware.com/select-by/category/OS/    -> 200, same 114 bytes
GET https://vetusware.com/select-by/category/Utils/ -> 200, same 114 bytes
body: <script>window.onload=function(){window.location.href="/lander"}</script>
GET /lander -> 200, 709-byte HTML shell with <div id="root"></div>, loading
  https://img1.wsimg.com/parking-lander/static/js/main.476be70c.js (React bundle, uses
  arrow functions and `const`) and .../main.4276ff80.css, plus wsimg "signals" analytics.
```

## Per-URL results

All three produced identical output (same screenshot statistics: coverage 0.3222, entropy 0.199,
load_ms about 6.3 s, 0 JS errors, empty stdout/stderr logs, exit null i.e. browser still running
and killed by the harness).

### 1. https://vetusware.com/

- Outcome: blank viewport (content area is a uniform dark slate fill). The scoreboard labels
  it "OK / dark-mode render"; that is a false positive, because the coverage figure is dominated by browser chrome and
  the content area is a single flat color. Treat as BLANK.
- Logs: empty. No JS/CSS/network errors reported, even with `javascript.options.showInConsole`
  and strict mode on. The lander bundle is modern JS (ES2015+ arrow functions, `const`, likely
  more); the lack of any error output means failure is silent in this build's log, or the bundle
  never ran or threw before reporting.
- Visual: nothing rendered, no text, no banner, no spinner. Toolbar, status "Done" are normal.
- Hypotheses: (a) the React parking lander needs ES2015+ syntax that SpiderMonkey 1.8.1 cannot parse (a
  SyntaxError in an external script should still appear in the console log; its absence is itself worth a card);
  (b) the 1999-era `window.onload` redirect worked (URL moved to /lander, unconfirmed since the URL
  bar is truncated); (c) body background `#1f2a33`-like dark color comes from the lander CSS applying while JS fails to populate `#root`.

### 2. https://vetusware.com/select-by/category/OS/

- Outcome: identical to URL 1 (server ignores path, redirects to `/lander`). Blank viewport, same dark fill, "Done".
- Logs: empty. Same hypotheses. Not a real category page, so no category-specific layout could be assessed.

### 3. https://vetusware.com/select-by/category/Utils/

- Outcome: identical to URL 1. Blank viewport, "Done", empty logs.

## Recommended follow-ups

1. Move card 264 to blocked: target is a parked domain; there is no Vetusware content to audit.
   Re-audit only if the site returns or a replacement host is chosen (suggest swapping the
   list for a live abandonware/driver archive).
2. Backlog card (scripts): `site_scoreboard.py` classifies a flat-colour viewport as "OK dark-mode"
   when the browser chrome inflates coverage. Compute coverage over the content area only (crop
   the toolbar/status bar), or sample the viewport region, so flat dark pages are tagged BLANK.
   Likely related to existing card 256 (scoreboard blank/jserr).
3. Backlog card (js/webcompat): verify that a SyntaxError in an external `<script src>` (ES2015+
   syntax such as arrow functions) is reported to the error console and log. Here nothing was logged
   despite a probable parse failure. A small modern-syntax-error probe page in rzTests would pin this.
4. Optional backlog card (webcompat): GoDaddy parking-lander (`img1.wsimg.com/parking-lander`)
   renders blank; low priority since it is a parked-domain page, but it is a common destination
   for dead retro sites and a blank page gives users no signal. Consider only if card 257
   (blank-viewport sites) wants a canonical example.

Uncertainty: I did not instrument the page (no DOM dump or console capture beyond the empty logs),
so the exact failure reason for the blank lander is inference, not confirmed.
