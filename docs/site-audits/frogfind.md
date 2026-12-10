# Site audit: frogfind.com

Date: 2026-12-09. Card 284. Build: obj-linux-release (Linux, Xvfb 1280x1024, throwaway HOME per URL
under /var/tmp, user.js with showInConsole/strict/dump enabled). Artifacts (outside repo):
`/tmp/rz-audit-frogfind/` (`run.sh`, `N-8.png`/`N-20.png`/`N-35.png` screenshots, `N.out`/`N.err`
logs, `N.rss`, `N.win`, `results.html`, `results-nocolumn.html`). Every run went through the RSS
watchdog (1.5 GB process-group limit); none tripped it.

Window size: the browser window was resized with xdotool to 1024x768 (xwininfo confirms
1024x768+0+0; viewport about 1008x625 after chrome and scrollbar) and F5 was sent.

## Summary

frogfind.com is reachable and healthy. All URLs load and render. No crashes, hangs, memory kills,
blank viewports or TLS errors (the site is plain HTTP; https returns the same content). stdout and
stderr were empty (0 bytes) for every run, so no JS/CSS/network errors were logged. One real
rendering defect was found: inconsistent left indentation of search result lines (see URL 2).

Verdict: site is alive and usable; the card does NOT need to go to blocked.

Note on server behaviour: the site is User-Agent dependent. Plain `curl` (default UA) gets a
25-byte body "Internet connection error" (HTTP 200) for `/` and for search URLs, while `curl` with
a Firefox 2 style UA gets the real 2 KB page. RetroZilla's UA is accepted, so browser results are
real. Control: `curl http://example.com` -> 200.

## Per-URL results

| # | URL | Outcome | Peak RSS (browser pid, sampled 3x) |
|---|-----|---------|-----------------------------------|
| 1 | http://frogfind.com/ | OK, renders cleanly | 137 MB (first sample, startup), 56-78 MB after |
| 2 | http://frogfind.com/?q=windows+98+retrozilla | Degraded (minor): result list indent mismatch | 78 MB |
| 3 | http://frogfind.com/options (sub-page linked from home) | OK, renders cleanly | 74 MB |
| 4 | http://frogfind.com/read?a=https%3A%2F%2Fgithub.com%2Frn10950%2FRetroZilla&k=... (reader-view proxy, from result link) | OK, renders cleanly | 74 MB |
| 5 | file:// copy of URL 2 HTML with `class="column"` removed (diagnostic only) | Same indent defect | 56 MB |

RSS was sampled with `ps -C retrozilla-bin` (max across processes, one browser at a time), 3
samples per run at about 8/20/35 s. The 137 MB figure for run 1 is the single highest sample, taken
during the first-run profile setup; all others stay under 80 MB. No growth over time.

### 1. http://frogfind.com/ (title "FrogFind!")

- Outcome: OK. Status bar "Done". Title, green/black logo, frog GIF (animated GIF decodes), tagline,
  search box, "Ribbbit!" button, link row (Weather | News | About | Options) and footer all render
  and are centered. Page is HTML 3.2 with a small inline stylesheet using `@media only screen`
  queries (min-width: 50em, max-width: 36em), which RetroZilla evaluates correctly (viewport is
  wider than 50em so the `body.column` max-width/margin rule applies).
- Logs: empty stdout/stderr.
- Issues: none visible.

### 2. http://frogfind.com/?q=windows+98+retrozilla

- Outcome: renders and is usable; search results (DuckDuckGo-backed) appear, links work, scrollbar
  present. Degraded in one respect: horizontal alignment of result lines is inconsistent.
- Observed: the header form, the two `<hr>` rules and the description text sit at the content box
  edge (x about 137 px in the 1024 px window, i.e. 3em body padding), but the green result title
  line and the grey URL line of each result start about 48 px further left (x about 89 px), at the
  padding edge. The description paragraph of each result is at the correct inset, so every result
  looks hanging-indented by 3em in the wrong direction. Titles also protrude left of the `<hr>`.
- Diagnostic (URL 5): with the `body.column` class removed (plain body, 8 px margin, 3em padding from
  the `min-width: 50em` media rule), the title lines start at x about 10 px (margin edge) while the
  rules, header and descriptions sit at x about 58 px. So the defect does not depend on the
  `max-width/margin:auto` rule; it depends on how the anonymous inline content after the block-level
  `<center>`/`<hr>` is laid out.
- Source markup (verified in the raw HTML): results are bare inline content directly in `<body>`:
  `<hr><br><a><font size=4 color=#008000><b>Title</b></font></a><br><a><font size=2>URL</font></a><br>
  description text<br><br><br>...`. There is no wrapper element, `dl`, `blockquote`, or indent
  style. Because the description text and titles are siblings in the same anonymous block, they
  should share the same left edge. Title/URL lines (inline `<a>` runs containing `<font>`) are
  placed 3em left of the plain text lines.
- Logs: empty.
- Hypotheses (not confirmed, no engine code was read): (a) anonymous block frame created after the
  last `<hr>` is positioned/sized against the padding box instead of the content box so the first
  inline frames of each line are offset, with plain text lines getting the padding re-applied by a
  second pass; (b) line box start for lines beginning with an inline element wrapping `<font>`
  ignores the parent's padding-left when the block was split by `<center>`/`<hr>`
  (block-in-inline splitting in nsCSSFrameConstructor). A reduced test case (body with
  `padding: 0 3em`, a `<center>` and `<hr>` then `<a><font>..</font></a><br>text<br>`) would
  confirm.

### 3. http://frogfind.com/options

- Outcome: OK. Heading, radio groups (Inline images, Page splitting, Text size) with "Large" and
  "Enormous" label sizes, Save button, rules and footer links all render correctly and aligned at
  the content edge. Radio buttons and form widgets look native.
- Logs: empty. No issues.

### 4. http://frogfind.com/read?a=https%3A%2F%2Fgithub.com%2Frn10950%2FRetroZilla&k=...

- Outcome: OK. The reader-view proxy converts a modern GitHub page to simple HTML: header with
  "Back to FrogFind!", "Browsing URL" field and Go! button, large GitHub logo image, headings,
  repo nav links, stats, and a bordered file table (name, commit message, age) all render with
  correct borders, column sizing and link colors. Status bar shows the hovered link target.
- Logs: empty. No issues. (Title bar text and long URL field truncate normally.)

## Recommended follow-up cards

1. layout: result-list line indent defect on frogfind search results (P2). Build a reduced
   reftest/rzTest: body with horizontal padding containing `<center>`, `<hr>`, then bare inline
   `<a><font><b>` lines and text separated by `<br>`; assert the left x of all line boxes is equal
   (negative control by comparing with the same content wrapped in a `<div>`). Investigate
   anonymous-block / block-in-inline frame construction and line start computation. This pattern
   (legacy markup with no container) is common on retro-friendly sites, so a fix likely helps other
   audits.
2. scripts/audit tooling (P3): note in `scripts/site_scoreboard.py` docs that frogfind returns a
   25-byte "Internet connection error" for non-browser User-Agents, so curl based pre-checks must
   send a browser UA; also the audit `run.sh` pattern `pkill -f` on the home path kills its own
   wrapper shell (exit 143); use a more specific pattern such as the full `retrozilla-bin ... -profile`
   command line.
3. No card needed for crashes, memory, TLS, JS or CSS: none observed.
