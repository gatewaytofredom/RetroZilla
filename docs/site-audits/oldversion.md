# Site audit: oldversion.com

Date: 2026-12-09. Card 265. Build: obj-linux-release/dist/bin/retrozilla (Linux, headless Xvfb).
Method: `scripts/site_scoreboard.py --sites /tmp/rz-audit-oldversion/sites.txt --wait 30`, throwaway HOME per URL,
user.js with showInConsole/strict/dump enabled. Artifacts (outside repo): /tmp/rz-audit-oldversion/out/20261209-102922/
(PNG screenshots, probe shots, per-URL logs, results.json). Network was available (curl returned HTTP/2 200 for the home page).
The site is alive and reachable; the card does not need to be blocked.

## Summary

| URL | Outcome | Exit | Load (stabilize) | JS errors logged |
| :-- | :-- | :-- | :-- | :-- |
| https://www.oldversion.com/ | OK (clean render of above-the-fold content) | none (alive at end) | ~6.3 s | 0 |
| https://www.oldversion.com/windows/ | OK, but it is a server 301 to `/` (identical page) | none | ~6.3 s | 0 |
| https://www.oldversion.com/windows/winamp/ | OK / partial: ad slot stuck on "Loading..." | none | ~6.3 s | 0 |

No crashes, hangs, blank viewports, TLS errors or redirect loops. TLS handshake succeeded (lock icon shown in status bar).
All three raw browser logs are 0 bytes (no stdout/stderr, no JS console output even with strict warnings on).

## Per-URL findings

### 1. https://www.oldversion.com/
- Outcome: rendered cleanly. Header "OLDVERSION.COM / BECAUSE NEWER IS NOT ALWAYS BETTER!", tagline, a five-tab strip
  (icon tabs) and a ranked list (Skype 3.8.0.188, ManyCam 2.6.1, DirectX 8.1) with icons and download counts.
- Visual notes: layout is orderly. A small dark-blue block sits at the right of the header at about (540,168); it is
  likely a collapsed or unstyled search/menu control (probably the site's responsive nav or search box that failed to
  lay out), so site search is not visibly usable. Tab icons are rendered but tab text is absent (icon-only by design
  per the site, not verified).
- Logs: empty.
- Caveat: the browser window in the capture was ~610x450 (not the 1024x768 the scoreboard assumes), so only the
  above-the-fold region was inspected; content below the fold was not seen.

### 2. https://www.oldversion.com/windows/
- Outcome: `curl -I` shows `HTTP/2 301` to `https://www.oldversion.com/`. RetroZilla followed it correctly; the
  screenshot is pixel-identical (same coverage/entropy) to the home page. No loop. Not a RetroZilla defect.
- Recommendation: replace this URL in the card/probe list with a real platform listing page when the card is revisited.

### 3. https://www.oldversion.com/windows/winamp/
- Outcome: page loaded (HTTP 200 via curl, title "Download Old Versions of Winamp for Windows"). Header and tagline
  render. Shows "ADVERTISEMENT" with a "Loading..." placeholder that never resolved in ~30 s, then a green
  "Showing versions for [Windows] Show all versions" bar and the start of a dark table/heading below.
- Version list and download links were below the fold and not captured; usability of downloads is therefore unverified.
- Logs: empty. No JS errors reported.
- Hypotheses for the stuck ad slot: the page uses `<script type="module" src=".../ov-consent....js">` (ES modules are
  unsupported in Gecko 1.8.1, so the consent module never runs) and a Google AdSense script
  (`pagead2.googlesyndication.com/.../adsbygoogle.js`) plus `ads.*.js` that likely depends on consent state or modern
  APIs. Silent failure is plausible since the log shows nothing. Other scripts are `defer` bundles on
  DigitalOcean Spaces (`common`, `search-autocomplete`, `detail`); whether they execute successfully is unconfirmed,
  because no errors were logged (the scoreboard's JS error counter reports 0, and the page may be failing silently).
  The ad placeholder is cosmetic, but a failed `defer` bundle could also explain the unstyled header block.

## Recommended follow-up backlog cards
1. audit/harness: make site_scoreboard.py honor the viewport (window is 610x450 vs. 1024x768 assumed) and add a
   scroll-and-capture mode so below-the-fold content (download tables) is audited.
2. webcompat: confirm whether `common.*.js`, `search-autocomplete.*.js` and `detail.*.js` from oldversion's CDN
   execute in RetroZilla (check search autocomplete, the header control at the right of the logo, tab switching on
   the home page); add a dump()/console probe to separate silent failure from success.
3. webcompat (low priority, shared with other audits): `<script type="module">` is ignored; consider a graceful
   no-op and verify nothing else blocks on consent scripts (ad "Loading..." stall).
4. Re-probe with interaction (click a tab, open a version download link, run site search) to validate usability.
