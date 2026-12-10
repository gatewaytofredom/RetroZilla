# Site audit: neocities.org

Date: 2026-12-09. Card 283. Build: obj-linux-release (Linux, Xvfb 1280x1024, fresh throwaway HOME
per URL under /tmp, user.js with showInConsole/strict/dump enabled, `-no-remote -profile`).
Artifacts (outside repo): `/tmp/rz-audit-neocities/` (`N-24s.png`, `N-36s.png`, `N-48s.png`,
`N.out`/`N.err`, `N.rss`, `run.sh`; N = 1 home, 2 browse, 3 browse?sort_by=views&tag=retro).
Every run was wrapped in the memory watchdog (kill above 1.5 GB RSS) plus `timeout`.

Window size: default ~610x450; `xdotool windowsize` to 1024x768 plus F5 worked (xdotool reported
Geometry 1024x768). Screenshots are 1024x768 (viewport about 1008x625), desktop layout.

## Summary

The site is alive and reachable (curl: HTTP/2 200 for all three URLs, sizes 21 KB, 231 KB and
145 KB bodies; control example.com also 200). All three URLs load over TLS and are usable: no
hang, no blank viewport, no memory kill. This card should NOT go to blocked. Defects are visual:
site thumbnails never render (WebP), the SVG logo and form inputs render as black, and the
"Websites > retro" heading shows a stray red "Activity" line.

Memory: peak RSS of the retrozilla-bin process (sampled by its own pid every 4 s for 48 s):
home 137 MB, browse 78 MB, browse?tag=retro 74 MB. Flat after load, no growth.

One anomaly: in the very first exploratory run of the home page (before the sampler was fixed)
the browser process disappeared between t=32 s and t=36 s with an empty stderr/stdout and no
exit status captured. Two later identical runs of the home page stayed up for the full 48 s, and
the other two URLs also did. Not reproduced; recorded as an unexplained, possibly external
(concurrent audits share the host) event, not a confirmed crash.

## Per-URL results

| URL | Outcome | Notes |
| :-- | :-- | :-- |
| https://neocities.org/ | Degraded layout (usable) | Status "Done"; text and nav readable; logo and inputs black |
| https://neocities.org/browse | Degraded layout (usable) | Page body rendered; every site thumbnail is a blank white box; status bar still "Transferring" at 48 s (Stop button active) |
| https://neocities.org/browse?sort_by=views&tag=retro | Degraded layout (usable) | Same as browse; plus stray "Activity" heading; tag filter prefilled "retro", sort "Views" correct |

Logs: `.out` is empty (0 bytes) for all three and `.err` is empty. No JavaScript error/warning
lines, CSS warnings, or TLS/network errors were logged. Caveat: an empty log is weak evidence;
the console may not report everything even with showInConsole enabled.

## Visual / usability issues

1. Home (`1-48s.png`): the hero neocities cat logo and "neocities" wordmark render solid black on
   the dark teal banner (illegible). The page loads `/img/neocitieslogo.svg` via `<img>`; that SVG
   is an `<svg>` wrapping a base64 PNG `<image opacity=".35">` (plus vector paths). Black output
   suggests SVG-in-img with an embedded raster image or `opacity` handling draws black/alpha as
   black.
2. Home signup form: the Username, Tags, Password and Email inputs are near-black rectangles
   with no visible border or text area contrast against the dark panel. neo.css declares
   `color-scheme: dark` and uses many `rgba(0,0,0,.x)` values; likely semi-transparent backgrounds
   or a dark colour-scheme default are composited incorrectly (hypothesis, CSS not bisected).
   Typed text legibility is untested. The hCaptcha widget ("Confirm you are human") is below
   the fold and is loaded from third-party hcaptcha.com; it was not exercised.
3. Browse pages (`2-48s.png`, `3-48s.png`): all site thumbnails are empty white cards. The
   page markup uses `/site_screenshots/.../index.html.540x405.webp` both as CSS `background-image`
   on `span.img-Holder` and as `<img class="neo-SS">`; the `<img src="/img/placeholder.png">`
   fallback is also not visibly drawn. WebP is not supported by Gecko 1.8.1, so blank thumbnails
   are expected from the lack of a WebP decoder (inference from markup; image requests were not
   inspected in a network log). Titles, usernames, view counts and tags render correctly, so
   browsing and navigation remain usable.
4. The page chrome (nav bar, red-bordered header, sort select, Update/Filter buttons, 4-column
   card grid) lays out correctly with no overlap. Cards in the first row have a darker border
   than later rows (a hover/focus style on the card under the pointer, likely benign).
5. `3-48s.png`: "Websites > retro" is followed by a red "Activity" heading that looks like a
   stray link or hidden tab label; the live site probably shows it differently. Low confidence.

## Root-cause hypotheses and recommended follow-up cards

1. Image: no WebP decoder; neocities and many modern sites serve WebP thumbnails. Options:
   libwebp-based decoder in `modules/libpr0n/` with a scalar-only build (Pentium II, no SSE) or
   send `Accept` headers without `image/webp` so servers fall back (check whether Neocities
   honors it; they appear to serve webp unconditionally). Card: "image: WebP decoder or Accept
   negotiation (neocities thumbnails)".
2. SVG: `<img src=*.svg>` containing embedded base64 PNG with `opacity` renders black. Card:
   "layout/svg: SVG-as-image with embedded `<image>` data URI and opacity renders black
   (neocities logo)". Needs a reduced rztest.
3. CSS: dark inputs on the signup form. Card: "layout/style: bisect neocities signup input
   styles (rgba backgrounds, color-scheme) rendering black". Verify by loading neo.css locally
   with the form markup.
4. Network: page status stayed "Transferring" at 48 s on browse pages, with progress bar active;
   confirm whether third-party site-thumbnail hosts or the WebP load keep the document from
   completing (not confirmed).
5. Anomaly: retest home page repeatedly with a status-capturing wrapper to see if the single
   disappearance at ~34 s reproduces; if so, capture core/gdb backtrace.
