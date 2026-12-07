# RetroZilla Site Scoreboard - M4 Baseline (kanban card 152)

Full M4 scoreboard run of `scripts/site_scoreboard.py` v2 over all 17 URLs in
`tests/sites.txt`, recorded 2026-12-07 (UTC stamp `20261207-003507`) on branch
`feat/152-site-scoreboard-v2-telemetry` @ `4b915aa1` (based on `nightly`
`4b915aa1`, 2026-12-06). Binary: `obj-linux-release/dist/bin/retrozilla` under
Xvfb 1024x768, fresh throwaway profile per site, `--wait 20`.

Artifacts (outside the source tree): `/tmp/rz-scoreboard/20261207-003507/`
(`results.json`, per-site `.png`/`.log`; `latest` symlink). Compared against
the previous recorded run `/tmp/rz-scoreboard/20261206-080038`.

## What v2 measures (card 152)

- **coverage**: fraction of pixels in the browser-window screenshot that
  differ from the modal pixel value (0.0 = uniform frame). Computed on the
  window only (root shot cropped past the black Xvfb surround), so it is a
  render-completeness signal, not window geometry.
- **entropy / mean / stddev**: Shannon entropy and moments of the same
  window crop. A dark-mode render has low mean but high coverage and is
  reported `OK` with `dark: true`; only a uniform frame (coverage ~ 0) is
  `BLANK`. The old mean-only BLANK heuristic could not tell these apart.
- **load_ms**: wall time until the render stabilizes (two consecutive probe
  screenshots within a 0.1% pixel-diff budget), our proxy for window onload
  completion time. `-` means the frame never settled within 20 s.
- **js_errors**: JavaScript error/warning lines in the browser log (profile
  `user.js` enables `showInConsole` + `strict`).
- **tag**: `INTERSTITIAL` for external anti-bot interstitials (reddit.com
  shreddit challenge shells), which are not engine layout bugs.

## M4 results (all 17 sites)

| URL | Status | load_ms | js_err | mean | entropy | coverage | tag |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| https://news.ycombinator.com/ | OK | 6248 | 0 | 0.830 | 0.400 | 0.558 | |
| https://lite.duckduckgo.com/lite/ | OK | 6220 | 0 | 0.918 | 0.209 | 0.335 | |
| https://www.google.com/ | OK | 6181 | 0 | 0.900 | 0.251 | 0.398 | |
| https://en.wikipedia.org/wiki/Main_Page | OK | 6286 | 0 | 0.898 | 0.327 | 0.543 | |
| https://example.com/ | OK | 6179 | 0 | 0.873 | 0.233 | 0.353 | |
| https://developer.mozilla.org/ | OK | 6231 | 0 | 0.904 | 0.305 | 0.582 | |
| https://www.reddit.com/ | OK | 6173 | 0 | 0.918 | 0.206 | 0.359 | INTERSTITIAL (shreddit anti-bot shell) |
| https://www.youtube.com/ | OK | 6218 | 0 | 0.585 | 0.292 | 0.655 | |
| https://stackoverflow.com/ | OK | 6180 | 0 | 0.930 | 0.187 | 0.310 | |
| https://text.npr.org/ | OK | 6178 | 0 | 0.913 | 0.232 | 0.349 | |
| https://old.reddit.com/ | OK | 6259 | 0 | 0.910 | 0.257 | 0.463 | INTERSTITIAL (logged-out shell) |
| https://www.bbc.com/ | OK | 10522 | 0 | 0.904 | 0.245 | 0.401 | |
| https://docs.python.org/3/ | OK (dark) | 6320 | 0 | 0.407 | 0.352 | 0.513 | |
| https://frogfind.com/ | OK | 6185 | 0 | 0.898 | 0.243 | 0.371 | |
| https://github.com/ | OK | - (never stable) | 0 | 0.924 | 0.200 | 0.310 | |
| https://lobste.rs/ | OK | 6285 | 0 | 0.904 | 0.280 | 0.397 | |
| https://en.wikipedia.org/wiki/Mozilla | OK | 8517 | 0 | 0.907 | 0.254 | 0.386 | |

## Findings vs the 2026-12-06 run

- **0 crashes / 17 sites** (old.reddit.com was CRASH in the compared run;
  now OK, tagged INTERSTITIAL: the logged-out "Welcome to Reddit" shell is
  an external anti-bot interstitial, not an engine crash).
- **Dark-mode vs blank now distinguishable**: docs.python.org/3/ renders its
  dark theme (mean 0.407) with coverage 0.513 and is `OK (dark)`, not BLANK.
- **INTERSTITIAL tagging works**: both reddit.com hosts tagged, matching the
  external anti-bot walls in `docs/live-site-audit-2026-12-06.md`.
- **Load telemetry**: most sites stabilize at ~6.2 s (probe cadence 2 s, two
  consecutive stable diffs); BBC 10.5 s; en.wikipedia.org/wiki/Mozilla 8.5 s;
  github.com never stabilizes within 20 s (asset-pipeline stall, card 177).
- **JS errors**: 0 logged errors on all 17 sites in this run.
- New in this M4 list: `https://lobste.rs/` (OK, cov 0.397) and
  `https://en.wikipedia.org/wiki/Mozilla` (OK, cov 0.386, load 8.5 s).

Opt-in only: this scoreboard is never invoked by `scripts/gate.py`.
