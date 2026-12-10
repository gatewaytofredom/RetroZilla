# Site audit: sourceforge.net

Date: 2026-12-09. Card 269. Build: obj-linux-release/dist/bin/retrozilla (Linux, Xvfb 1280x1024x24).
Method: custom timeout-wrapped driver (`timeout 120 xvfb-run -a -s "-screen 0 1280x1024x24"`), throwaway HOME under
/var/tmp, profile user.js with showInConsole/strict/dump enabled, launched with `-no-remote -profile ... -width 1024
-height 768`. Screenshots (root window) taken at 15, 30 and 45 s per URL. Artifacts (outside repo):
/tmp/rz-audit-sourceforge/ (`<name>-{15,30,45}.png`, `<name>.log`, `<name>.wininfo`, `<name>.status`).
The three URLs were first probed concurrently, then the sevenzip files URL was re-run alone to rule out
concurrency effects (same result).

Actual window size: the `-width/-height` flags were ignored; `xwininfo` reports the browser window as 610x450 in every
run (same finding as earlier audits). The sites therefore see a ~600px viewport.

## Summary

| URL | Outcome | Exit | Window title | Browser log |
| :-- | :-- | :-- | :-- | :-- |
| https://sourceforge.net/ | Blank viewport: Cloudflare "Just a moment..." challenge never completes | alive at 45 s | "Just a moment... - RetroZilla" | no JS/CSS/TLS output |
| https://sourceforge.net/directory/os:windows/ | Blank viewport: same Cloudflare challenge (server returns HTTP 403, `cf-mitigated: challenge`) | alive at 45 s | "Just a moment... - RetroZilla" | no JS/CSS/TLS output |
| https://sourceforge.net/projects/sevenzip/files/ | Blank viewport: same challenge (reproduced solo) | alive at 45 s | "Just a moment... - RetroZilla" | no JS/CSS/TLS output |

No crashes, no hangs (UI stays alive, status bar says "Done" with a lock icon, so TLS handshake succeeded), no
redirect loops, no network errors. The site is alive and reachable; this card does not need to be blocked on
reachability. Real content could not be audited because all pages are gated by a Cloudflare managed challenge.

The only stderr line in each log is `retrozilla-bin: Fatal IO error 11 (Resource temporarily unavailable) on X server`;
it appears when the harness tears Xvfb down after the run and is not a page-load fault.

## Evidence for the challenge

- Window title in every run: "Just a moment... - RetroZilla" (the Cloudflare interstitial title), viewport entirely white
  in all three screenshots at 15/30/45 s, so the challenge never resolves (no redirect to the real page).
- `curl -sI` with the RetroZilla UA: `/directory/os:windows/` returns `HTTP/2 403`, `server: cloudflare`,
  `cf-mitigated: challenge`. `/` and `/projects/sevenzip/files/` returned 200 to curl and real content
  (`<title>7-Zip - Browse Files at SourceForge.net`), but RetroZilla was served the challenge on all three. Cloudflare's
  decision is evidently based on TLS fingerprint / header profile / JS capability, not just the UA string.

## Per-URL findings

### 1. https://sourceforge.net/
- Outcome: blank white viewport, title "Just a moment...". No visible text, spinner or checkbox (the challenge page
  needs modern JS and CSS, and renders nothing legible in Gecko 1.8.1).
- Logs: empty apart from the teardown line. No JS error lines even with strict warnings on, so the challenge script is
  either not executing or failing silently.
- Usability: none; site unusable for the user, nothing to click.

### 2. https://sourceforge.net/directory/os:windows/
- Outcome: identical blank challenge page. Server explicitly answers 403 with `cf-mitigated: challenge`.
- Same logs and usability as above.

### 3. https://sourceforge.net/projects/sevenzip/files/
- Outcome: identical blank challenge page, reproduced when run alone.
- Not verified: whether the download redirector (`/download` to a mirror) works, since the listing is never reached.

## Root-cause hypotheses

1. Cloudflare Turnstile/managed challenge requires ES5+ features absent in SpiderMonkey 1.8.1 (e.g. `Object.defineProperty`
   on DOM, `Function.prototype.bind`, `JSON`, `fetch`/`Promise`, `postMessage` to an iframe, `crypto.subtle`), so the
   challenge script dies silently (no console message) and no fallback UI is drawn.
2. Challenge likely also fingerprints the TLS ClientHello (legacy NSS: TLS 1.0/1.1 or limited 1.2 suites, no SNI quirks,
   no ALPN h2). It may reject outright, in which case no engine work can pass it.
3. Blank rendering (rather than the static "Enable JavaScript and cookies to continue" / noscript text) suggests the
   challenge document hides its body via CSS or script that RetroZilla fails to run or style. This part is potentially
   fixable: at minimum the fallback text should show.

## Recommended follow-up backlog cards

- Card A (webcompat/diagnostic): capture the Cloudflare challenge HTML/JS for one URL via a script-level fetch and
  determine why nothing is painted (view-source, `dump()` of `document.body.innerHTML`, console). Identify the first
  unsupported API and whether a minimal shim could draw the "Just a moment" noscript/fallback content.
- Card B (netwerk/security): report which TLS versions/ciphers/ALPN the legacy NSS stack offers and compare against
  Cloudflare's accepted profiles; document whether the interstitial is TLS-fingerprint gated (cross-link existing
  scoreboard interstitial handling and card 257 blank-viewport sites).
- Card C (scripts): teach `scripts/site_scoreboard.py` to tag "Just a moment..." title as INTERSTITIAL (Cloudflare),
  alongside the reddit markers, so Cloudflare-gated sites are not counted as engine layout failures. Also make the
  scoreboard honor a 1024x768 window (the window is 610x450 regardless of `-width/-height`).
- Card D (audit follow-up): re-audit sourceforge.net after a challenge-bypass-capable change, or via a non-Cloudflare
  mirror/cached copy, to get actual layout, nav, search and download-link data; none was collected here.
