# Site audit: 68k.news (card 285)

Date: 2026-12-09. Build: obj-linux-release/dist/bin/retrozilla (Linux, GTK2) under `xvfb-run -a`, fresh throwaway HOME per URL, memory watchdog (1.5 GB RSS group limit), 50 s run timeout. Raw logs and screenshots: `/tmp/rz-audit-68k-news/` (outside the repo).

## Summary

68k.news is not a standalone site any more. It answers every request with `301 Moved Permanently` to `http://frogfind.com/news` (FrogNews, part of FrogFind), for both `68k.news` and `www.68k.news`. The card's second URL (`http://68k.news/index.php?section=technology`) returns `404` (the `index.php` and `robots.txt` paths 404 on the 68k.news host, which is an AWS ELB front). The site is reachable and alive, so the card should NOT go to blocked; the card's URL list is stale and should be updated.

All tested pages rendered cleanly. No crashes, hangs or memory spikes.

| # | URL tested | Outcome | Peak browser RSS |
|---|------------|---------|------------------|
| 1 | `http://68k.news/` (301 to `http://frogfind.com/news`) | OK, rendered cleanly | about 60 MB |
| 2 | `http://frogfind.com/news?s=technology` (live substitute for the card's dead `index.php?section=technology`) | OK, rendered cleanly | about 62 MB |
| 3 | `http://frogfind.com/news?a=<google-news-rss-url>` (article proxy page, a Google blog post) | OK, rendered cleanly | about 56 MB |

RSS was sampled with `ps -o rss= -p <retrozilla-bin pid>` about 7 times per URL over roughly 28 s. Memory-guard kills: none. Crashes: none. Browser exit status 124 in the logs is only my own `timeout` ending an otherwise idle, healthy browser.

## Network and reachability evidence

- Control: `curl http://example.com/` returned 200 in 0.1 s.
- `curl http://68k.news/` returned `301 Location: http://frogfind.com/news` (59 byte body). `https://68k.news/` answers 405 to HEAD (ELB), not tested further in the browser.
- `curl http://68k.news/index.php?section=technology`: 404, 0 bytes. The card's URL is wrong.
- Server-side UA sniffing: FrogFind returns a 25 byte body `Internet connection error` (HTTP 200) to the default curl User-Agent for every path, but serves the real 70 KB page when sent a Gecko 1.8-era Firefox UA. RetroZilla's own UA works, so this does not affect the browser. Noted because anyone triaging with plain curl will see a false "dead site".
- No HTTPS/TLS was exercised: everything is plain HTTP (the site is built for vintage clients).

## Per-URL findings

### 1. http://68k.news/

- Load: redirect followed once, final URL bar `http://frogfind.com/news`, status bar "Done". Not a redirect loop.
- Logs: stdout/stderr contained only `XGetInputFocus returned the focused window of 1` (Xvfb/xdotool noise) and `Gtk-Message: Failed to load module "canberra-gtk-module"` (host GTK, not RetroZilla). With `javascript.options.showInConsole` and strict warnings enabled, no JS or CSS errors were reported. The page is HTML 3.2 doctype with an inline `<style>` using `@media only screen` (min-width: 50em, max-width: 36em) rules.
- Visuals (viewed at 1024x768): masthead "FrogNews!" (green/black), centered category nav (Top | World | Nation | Business | Technology | Entertainment | Sports | Science | Health), "United States edition (change)", horizontal rule, then bold headline links each followed by a source/time line and a bulleted list of related stories with small publisher names. Layout is centered in a column about 740 px wide; no overlap, no missing images (page has none), links underlined and clickable.
- Window: default 610x450; `xdotool windowsize` to 1024x768 plus F5 worked; the small-window screenshot is also saved (`home-small.png`).

### 2. http://frogfind.com/news?s=technology (substitute)

- Load: clean, "Done". Nav correctly bolds "Technology"; heading "Technology news" followed by story clusters.
- Logs: same two noise lines only.
- Visuals: identical template, correct. The em dash glyph in the headline "Grow Up-and Hired" renders correctly (UTF-8 handled).

### 3. Article proxy page (`/news?a=...news.google.com/rss/articles/...`)

- Load: clean. Frogfind fetches the publisher page (here blog.google) server-side and re-serves it stripped down: "Back to FrogFind! | Browsing URL: [text field] [Go!] Options" bar, title, date, body text, author lines, rules.
- Logs: noise only.
- Visuals: a stray thin dark-orange vertical bar appears under the date (probably a stripped icon/border-left element from the proxied markup, or an empty `<blockquote>`/styled `<hr>`); the Google logo image rendered. Cosmetic and likely caused by upstream markup rather than RetroZilla. Not verified in another browser.
- Side observation: the first link on the home page (a Google News RSS article URL) returned `502` with an empty title from the proxy when fetched via curl at audit time, and one other article returned a "This site blocks FrogFind, and there's no saved copy" notice. Those are server-side proxy conditions, not browser bugs.

## Root-cause hypotheses

- Nothing RetroZilla-specific failed. The only defect is the stale card URL set (host consolidation to frogfind.com, `index.php?section=` scheme replaced by `/news?s=`).
- The stray orange bar in the article proxy page is a minor candidate for a CSS/HTML quirks check (border on an empty inline/block element), low value.

## Recommended follow-ups

1. Update `kanban/01-backlog/285` (or any site list such as the scoreboard list) to use `http://frogfind.com/news`, `http://frogfind.com/news?s=technology`, and a `/news?a=` article URL, and note the 68k.news to frogfind.com 301. Optional: add `frogfind.com/news` as a lightweight "plain HTML 3.2 + @media" regression site in `scripts/site_scoreboard.py`.
2. Low priority: minimal repro of the stray vertical bar under the date on the proxied blog.google article (save `/tmp/rz-audit-68k-news/a.html`-style fetch and compare in a reference browser). File only if it reproduces as a RetroZilla-specific difference.
3. No crash, memory, TLS or JS cards are warranted from this site.
