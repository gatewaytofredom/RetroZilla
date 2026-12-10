# Site audit: github.com

Date: 2026-12-09. Card 268. Build: obj-linux-release (Linux, Xvfb, throwaway HOME under
/var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-github/` (`N-25s.png`/`N-40s.png` for URLs 1-4 are `1-25s.png` ... `4-40s.png`;
`L-*.png`, `M-*.png` long runs; `*.out`/`*.err` logs; `M.trace`, `G.trace`; `ua.html`,
`releases.html`, `issues.html`, `light.css` raw HTTP captures).

Window size: Xvfb screen was 1280x1024 but the RetroZilla window was still 610x450 at 0,0
(xwininfo), so the viewport is only about 608x305. Page bottoms were not captured.

## Summary

The site is alive and reachable (curl: HTTP/2 200 for all four URLs; HTML 272-382 KB; TLS 1.2 /
1.3 only, ECDSA/ECDHE-RSA AEAD suites). In RetroZilla every URL stayed a blank white viewport for
at least 60 s with the status bar stuck on "Read github.githubassets.com", the throbber animating,
the progress bar full and the lock icon shown (TLS handshake succeeded). Nothing was ever painted.

HIGH PRIORITY FINDING: runaway memory growth followed by SIGKILL. A single browser loading
`https://github.com/` reached about 14.4 GB RSS within roughly 75 s and was killed with SIGKILL
by the coordinator because the host was out of RAM (my run N, exit=137 after 79 s; pid 2493554).
This was an external kill, not a normal crash (no SIGSEGV, no backtrace, no core). I did not get
an RSS time series for that run, so the growth curve is only "about 14.4 GB at ~75 s" (the
coordinator's reading). Treat any github.com load as a memory-exhaustion hazard and always run it
with an RSS watchdog.

The site is not dead; the card should not go to blocked for reachability. It fails because of
the browser (blank page plus memory blow-up), which is a P1 compat bug.

## Network / environment evidence

```
GET https://github.com/rn10950/RetroZilla         -> 200, 382041 bytes, 30 unique <link rel=stylesheet>, 13 <script>, 6 type="module"
GET https://github.com/rn10950/RetroZilla/releases -> 200, 287819 bytes
GET https://github.com/rn10950/RetroZilla/issues   -> 200, 272800 bytes
openssl s_client: github.com and github.githubassets.com refuse TLS 1.0/1.1; accept TLS 1.2 and 1.3.
github.com cert negotiates ECDHE-ECDSA-AES128-GCM-SHA256; githubassets uses ECDHE-RSA-CHACHA20-POLY1305
  (curl default). RetroZilla did complete TLS (lock icon, "Read github.githubassets.com").
html: <meta name="color-scheme" content="light dark">; theme CSS (light/dark x 8) all <link media="all">;
  light-*.css is 87 KB with ~608 var(--...) references; no @layer/@container/:has() in light css.
Page is a React app (react-app.embeddedData) with type="module" scripts.
```

## Per-URL results

Each URL was loaded in its own browser (four concurrent browsers, 60 s limit, screenshots at 25 s
and 40 s, all viewed). All four were identical in outcome. stdout and stderr logs were empty
(0 bytes) for every run, so no JS error, CSS or network message was reported despite showInConsole.

### 1. https://github.com/
- Outcome: blank viewport / apparent hang (still "loading" at 25, 40, 60, 100 s: white content area, status
  "Read github.githubassets.com"). Three further single-browser runs of this URL (L, M, N, 110-150 s limits)
  confirmed the blank state until the browser disappeared: in M the process was gone between 110 s and 120 s
  (screenshots 90/100/110 s blank at identical pixel mean 0.19, 120 s onward all black); in L the window was gone
  by 135 s (black root); in N the process was SIGKILLed at 79 s at about 14.4 GB RSS. Exit codes: L recorded 124
  (my timeout wrapper; the window was nevertheless already gone), M not recorded, N 137 (SIGKILL).
- Visual: nothing to assess; browser chrome renders correctly. Window 610x450.
- Memory: see high priority finding. This is the only URL for which unbounded growth was observed. URLs 2-4 each
  ran for 60 s (concurrently with it) without being killed, but no RSS was sampled for them, so they are not
  proven safe.

### 2. https://github.com/rn10950/RetroZilla
- Outcome: blank viewport, load never completes within 60 s (status "Read github.githubassets.com"). Throbber still
  animating at 40 s. No crash within the window. Not run beyond 60 s.

### 3. https://github.com/rn10950/RetroZilla/releases
- Outcome: blank viewport, same state as 2. Not run beyond 60 s.

### 4. https://github.com/rn10950/RetroZilla/issues
- Outcome: blank viewport, same state as 2. Not run beyond 60 s.

## Guarded-retry attempts (per coordinator instruction)

- Run P (unrestricted, RSS sampling) was started before the instruction arrived; I stopped it after 6 s.
- Run G (subshell `ulimit -v 2097152`, one browser, 2 s RSS sampling, self-kill above 1.5 GB):
  retrozilla-bin died with SIGSEGV (exit 139, "Segmentation fault (core dumped)") after about 4-6 s, before
  loading anything. Normal VSZ for an idle browser here is about 800 MB and the X/GTK/GL stack maps more; a 2 GB
  address-space cap evidently makes some mapping/allocation fail and the browser crashes on a NULL result. No further
  retries were made, so the URL-to-memory correlation is not narrowed beyond "https://github.com/ in runs L, M, N".
  The startup segfault under a low RLIMIT_AS is itself a (minor) robustness bug: allocation failure should not
  segfault at startup.

## Root-cause hypotheses

1. Render blocking on stylesheets: the document links about 30 stylesheets (plus unused theme variants), and the
   page paints nothing until all are loaded. A stall or endless reload of one `githubassets.com` resource would
   produce exactly "blank white, Read github.githubassets.com". Likely candidates are an HTTP/1.1 connection
   limit/queue stall, a TLS session or cert-chain issue on the second host, or a CSS file whose parse fails to
   terminate (87 KB themes with hundreds of `var()` references, modern at-rules, `:is()/:where()`).
2. Unbounded memory growth during CSS parse/cascade or script evaluation: 14 GB in about 75 s points to an infinite
   loop that allocates (CSS error-recovery loop on unsupported syntax such as nested rules, `@layer`, `color-mix()`,
   or a style-resolution loop caused by custom property fallbacks), or the HTTP/network layer accumulating
   data (e.g. repeated re-reads of a body, content-encoding such as brotli/zstd mishandled and buffered).
3. Content negotiation: curl succeeds, but RetroZilla advertising Accept-Encoding it cannot decode (br/zstd) or
   a missing header combination could make the CDN return something it loops on. Not verified.
4. ES module scripts (`type="module"`) are ignored by Gecko 1.8.1, so the React app would never hydrate, but this
   would produce a degraded (server-rendered) page, not a blank page, so it is not the primary cause.

## Recommended follow-up backlog cards

1. P0 (bug): github.com unbounded memory growth (14 GB in 75 s) during page load; bisect by fetching the HTML
   and each githubassets CSS/JS into local files under a `ulimit`/RSS watchdog to find the trigger; add a
   guarded reproduction script under `scripts/` that kills at a RSS cap. Add a regression rzTest on the offending
   construct once isolated.
2. P1 (network): determine why the load stalls at "Read github.githubassets.com" (log
   `NSPR_LOG_MODULES=nsHttp:5,nsSocketTransport:5`, check connection count per host, Accept-Encoding, HTTP/2 or
   TLS ALPN fallbacks, TLS 1.2 ECDSA/CHACHA20 suite negotiation across both hosts).
3. P1 (layout/style): bisect the githubassets stylesheets for parse hangs or pathological cascade cost; save them
   locally and load as file:// with a time limit.
4. P2 (robustness): browser segfaults at startup under `RLIMIT_AS` of 2 GB; check allocation-failure paths in
   startup (XPCOM, GTK/gfx, JS runtime arena sizing).
5. P2 (tooling): make `scripts/site_scoreboard.py` use a larger window than 610x450 (window does not follow the Xvfb
   screen size) and add an RSS cap/watchdog so a memory runaway cannot take down the host.
6. P3 (webcompat, after the above): re-audit github.com sub-pages once the home page renders, including the
   releases download links and issues list, which could not be assessed here.
