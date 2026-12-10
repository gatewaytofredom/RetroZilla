# Site audit: winworldpc.com (card 261)

Date: 2026-12-09. Build: `obj-linux-release/dist/bin/retrozilla` (Linux, GTK2) under Xvfb 1024x768, throwaway HOME and profile (`user.js` with `javascript.options.showInConsole`/`strict`), driven by `scripts/site_scoreboard.py --sites <file> --wait 40`. Artifacts (screenshots, logs, results.json, raw HTML) are in `/tmp/rz-audit-winworldpc/` (`out/latest/`). The site is live and reachable: `curl` returned HTTP 200 over TLS (verify result 0) for three URLs and a deliberate server-side 403 for search.

Note on viewport: the browser window opened at about 610x450, so the content area is roughly 590x305 px (below the 768 px Bootstrap `md` breakpoint). Screenshots show only the top of each page, and the site renders its mobile (collapsed navbar) layout. Findings about wide-layout rendering are therefore not covered by this run.

## Stack facts (from fetched HTML)

Express/nginx, HTTPS only, `/` 302 to `/home`. Bootstrap 4.6.2 CSS/JS, jQuery 3.5.1, popper 1.16.1 from cdn.jsdelivr.net (with SRI), plus Google Tag Manager and AdSense scripts, `lazyCarousel.js`, `sluggifyUI.js`, `saProductIcon.js`, `bootstrap-multiselect.js`.

## Per-URL results

| URL | Outcome | Exit | JS errors logged | Load settle |
| :-- | :-- | :-- | :-- | :-- |
| `https://winworldpc.com/` | OK, degraded (mobile layout, toggler icon missing) | none (killed by harness at timeout) | 0 | ~8.5 s |
| `https://winworldpc.com/library/operating-systems` | OK, degraded (same) | none | 0 | ~6.3 s |
| `https://winworldpc.com/product/windows-98/98-second-edition` | OK, degraded (narrow text column, same toggler) | none | 0 | ~14.6 s |
| `https://winworldpc.com/search?q=windows+95` | Server-side HTTP 403, page rendered correctly | none | 0 | ~6.2 s |

No crashes, hangs, redirect loops, TLS errors, or blank viewports. Status bar reached "Done" and the padlock showed in every case. All four browser logs (stdout/stderr) were empty (0 bytes), so there are no console, CSS, or network errors to report. Caveat: an empty log means `showInConsole` produced nothing, not proof that no script failed silently.

### 1. `/` (redirects to `/home`)

Renders the header "WinWorld", the heading "WinWorld from the past, to the present, for the future" (blue, large, mixed italic span), intro paragraph, and the footer "(c) 2026 WinWorld | Powered by Adventure". Text, colors and fonts look correct.

Issues:
- The navbar toggler (Bootstrap 4 hamburger, `.navbar-toggler-icon`) draws as an empty rounded rectangle with no three-bar icon. Bootstrap 4.6 paints the icon as a `background-image` using an inline `data:image/svg+xml` URI. Hypothesis: RetroZilla/Gecko 1.8.1 has no SVG support for CSS background images (or no data: SVG decode in `imgIRequest`), so the nav menu (the only way to reach the Library/Search links at this width) has no visible affordance. Recommended card: "layout/gfx: SVG data: URI as CSS background-image (Bootstrap 4 navbar-toggler, custom-select arrows, form-validation icons)". Verify with a minimal rzTest page first, since the engine does ship `layout/svg/`.
- The viewport is mobile-width, so the nav links are collapsed. Re-test with a larger window (e.g. `-width`/xdotool resize to 1024 wide) to evaluate the desktop navbar and the carousel on the home page; not done here.
- The footer is stuck to the bottom of the visible viewport (sticky-footer CSS), which looks right. The page area scrolls (scrollbar present).

### 2. `/library/operating-systems`

Renders the tab pills (OS, Application, Game, DevTool, System) with the active pill filled blue, a "DOS & CP/M" section with the MS-DOS logo image floated left and a link list on the right (86-DOS, Breadbox Ensemble, Concurrent CPM-86, ...). Images load (the `saProductIcon` logo is visible). Layout is correct for what is visible.

Issues: same toggler icon problem. Only the first section was visible (about 190 px of content height), so the lower library sections and the multiselect widget were not seen. A scrolled capture or larger window is needed to cover them.

### 3. `/product/windows-98/98-second-edition`

Renders the title "Windows 98 Second Edition" (the edition in a grey, smaller span) and the description text with a working blue link to "Windows 95". Page source has about 13 carousel items (`lazyCarousel.js`), a card/download list with many `badge-secondary`/`badge-warning` tags (29 each), and Google ads.

Issues:
- The text column wraps at about 400 px while the viewport content is about 590 px wide, leaving about 190 px of unused space on the right. This may be an intended column (for example `col-8` plus a floated or hidden sidebar/ad slot) or a flex/float width bug. Cannot be settled from one clipped screenshot. Hypothesis: a flex `col` containing an AdSense `<ins>` or carousel with an unresolved width. Follow-up: compare with a modern browser at the same 590 px width.
- This page was the slowest to settle (about 14.6 s), likely from the carousel images, jsdelivr scripts and the (probably unreachable or blocked) AdSense and Tag Manager requests. Not measured per request.
- The carousel, badges, and download list lie below the fold and were not examined.

### 4. `/search?q=windows+95`

The server answers HTTP 403 with a small HTML page: "Access denied: Sorry, search is currently disabled. Updates will be posted to the main page when available." The same 403 was returned by `curl` with a default UA and with a Firefox 2 / Gecko 1.8.1 UA string, so this is not UA-based blocking of RetroZilla. RetroZilla rendered the page correctly (centered heading, paragraphs, links). Search is unusable on this site regardless of browser. This is the only non-OK result and it is a site-side limitation, not an engine bug.

## Root-cause hypotheses summary

1. Missing navbar toggler icon: SVG data URI background images (high confidence the cause is SVG-in-CSS-background support, unverified).
2. Product page narrow text column: unclear (layout bug versus site design); needs a reference render.
3. Slow load on the product page: third-party ad/analytics scripts and many lazily loaded carousel images; needs a network trace.

## Recommended follow-up backlog cards

1. layout/gfx: render `data:image/svg+xml` CSS backgrounds (Bootstrap 4 `.navbar-toggler-icon`); add an rzTest with a minimal page and a proof block.
2. scripts: let `site_scoreboard.py` or the audit flow set the window size (or use a 1280 px wide window) so desktop breakpoints, below-the-fold content and the carousel can be audited; add scrolled/full-page screenshots.
3. audit follow-up for winworldpc at desktop width: re-check navbar dropdowns (Bootstrap 4 jQuery/popper JS), carousel (`lazyCarousel.js`), `bootstrap-multiselect`, and the download page flow.
4. webcompat: investigate the product-page text column width against a modern browser reference.
5. (optional) record network timing for third-party hosts (jsdelivr SRI, AdSense, GTM) to explain the 14 s settle time.

## Card disposition

The site is reachable and not dead, so this card should not move to blocked. The search URL is disabled by the site itself; document that, no engine work needed for it.
