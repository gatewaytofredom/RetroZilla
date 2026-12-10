# Site audit: old.reddit.com

Date: 2026-12-09. Card 280. Build: obj-linux-release (Linux, Xvfb 1280x1024, fresh throwaway HOME per
URL under /var/tmp/rz-audit-old-reddit-home/hN, user.js with showInConsole/strict/dump enabled, every run
wrapped by an RSS watchdog that kills the process group above 1.5 GB). Artifacts (outside repo):
`/tmp/rz-audit-old-reddit/` (`N-10.png`, `N-20.png`, `N-35.png` screenshots, `N.out`/`N.err` logs, `N.info`
window size + RSS samples, `login.html`/`login.hdr` raw capture of the redirect target).

Window size: the RetroZilla window opened at the default ~610x450; `xdotool windowsize` to 1024x768 plus F5
worked (xwininfo confirmed 1024x768; viewport about 1008x625 after chrome).

## Summary

Reddit is reachable (DNS, TCP and TLS 1.3 with a valid `*.reddit.com` cert all fine; control site
example.com returned HTTP/2 200 from the same host), but it is **gating this network/client**:

- curl with a browser-like User-Agent: HTTP 403 "whoa there, pardner! Your request has been blocked due
  to a network policy" (reddit "Blocked" page, server `snooserv`) for all three card URLs, for
  `https://old.reddit.com/`, for `www.reddit.com` and for the `.json` endpoint.
- curl with the default UA: HTTP 302 to `https://old.reddit.com/login/?reason=lor2&dest=<original URL>`.
- RetroZilla (UA is the browser's own) gets the same 302 to the login wall for every URL, so none of the
  three subreddits' real content was ever served. This is an anti-bot / logged-out login wall, not an
  engine failure. Card URLs are not wrong (they are valid subreddits); they are simply not viewable
  logged-out from this IP. Substitution was not possible: every old.reddit.com path is behind the same gate.

Recommendation: this audit cannot assess subreddit rendering. Move card 280 to blocked (site gated by
reddit network policy and login wall; no anonymous content reachable). Re-run only with a logged-in
profile or from a different network.

No crashes, hangs, timeouts or memory-guard kills occurred. Peak browser RSS about 72 MB (sampled at
~16 s, ~24 s and ~39 s after launch by browser pid group), flat across samples.

## Per-URL results

All three runs were identical in outcome (screenshots `1-*`, `2-*`, `3-*` viewed; 10/20/35 s frames
pixel-identical in layout).

### 1. https://old.reddit.com/r/vintagecomputing/
- Outcome: redirect to login wall (302), page loads to status "Done", lock icon shown (TLS OK).
  URL bar shows `https://old.reddit.com/login/?reason=lor2&dest=https%3A%2F%2Fold.reddit.com%2Fr%2Fvintagecomputing%2F`.
  Classification: anti-bot/login interstitial. Not a redirect loop (single hop, stable at 35 s).
- Visual: a 55 px white strip with black left/right/bottom borders at the top, then a gray speech-bubble
  tiled background (a base64 PNG `<img>`/background) filling the viewport. No login form, no text, no
  logo is visible. Static HTML capture of the login target (190 KB, 1 `<style>` with ~940 `var(--...)`
  references, 0 `<script>`, 0 `<form>`, 0 `<input>`) contains no form markup, so the empty look may be
  what reddit serves a non-logged-in non-JS client rather than a RetroZilla rendering bug. This cannot be
  proven without a reference modern browser on the same IP.
- Logs: stdout empty. stderr contains only repeated GTK noise
  (`Gdk-CRITICAL: gdk_window_get_visual: assertion 'GDK_IS_WINDOW (window)' failed` and
  `gdk_x11_visual_get_xvisual: assertion 'visual != NULL' failed`, 8 occurrences in run 1). No JS error,
  CSS or network messages despite showInConsole.
- Memory: peak RSS about 71.8 MB.

### 2. https://old.reddit.com/r/windows98/
- Outcome and visual: identical to URL 1 (login wall, `dest=.../r/windows98/`). Peak RSS about 71.8 MB.
  Logs: GTK Gdk-CRITICAL noise only.

### 3. https://old.reddit.com/r/retrobattlestations/
- Outcome and visual: identical to URL 1 (login wall, `dest=.../r/retrobattlestations/`). Peak RSS about
  71.8 MB. Logs: GTK Gdk-CRITICAL noise only.

## Harness findings (not site findings)

- Killing a browser (SIGTERM then SIGKILL) and relaunching with the same `$HOME` shows the modal
  "Your current browsing session crashed. Which session do you want to recover?" dialog, which covers the
  page and fully invalidates later screenshots (the dialog is oversized: it extends beyond the 1280x1024
  screen with the list taking the full width). `browser.sessionstore.resume_from_crash=false` in user.js
  did not suppress it. Audits must use a fresh HOME per URL (as done here) or this dialog hides results.
- That session-restore dialog is itself rough: window placed at 335,410 and not sized to its content.

## Root-cause hypotheses

1. The 403 for browser-like UAs is reddit edge policy (`snooserv`, "network policy"), keyed on IP/ASN or
   client fingerprint; unrelated to RetroZilla.
2. RetroZilla gets the login wall rather than the 403 block, which suggests its UA/TLS fingerprint is
   not hard-blocked, but old.reddit.com forces logged-out traffic to `/login/?reason=lor2`.
3. The login page is a modern design-system page (`theme-beta`, ~940 CSS custom properties, `rem`
   units). RetroZilla (Gecko 1.8.1) has no `var()` support, so any content styled via these variables
   would lose color, size and spacing, which would explain an empty-looking page even if form markup were
   present in a client-rendered path. Unverified: the static HTML had no form at all.

## Recommended follow-up cards

1. webcompat: re-audit old.reddit.com with a logged-in profile (cookie seeded) or from another network, to
   assess real subreddit rendering. Blocked on access, not on engine work.
2. layout/css: investigate CSS custom property (`var(--x)`) fallback behaviour on pages that rely on
   them (affects github.com and the reddit login page alike); decide whether a limited `var()` shim is
   worth it.
3. browser: session-restore "session crashed" dialog is oversized and not suppressible by
   `browser.sessionstore.resume_from_crash`; consider a pref that works, and sizing the dialog to the
   screen. Also useful for audit and scoreboard harnesses.
4. gtk widget: `Gdk-CRITICAL gdk_window_get_visual` / `gdk_x11_visual_get_xvisual` assertions on every
   run (window-less GdkWindow visual queries); low priority noise reduction.
5. scripts: teach `scripts/site_scoreboard.py` to tag a final URL of `old.reddit.com/login/` as
   INTERSTITIAL (it currently keys on host only).
