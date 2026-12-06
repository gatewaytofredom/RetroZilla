# Card 121: Blank & Slow Page Triage (`docs/site-triage.md`)

Triage of the six sites flagged in Card 121 (`example.com`, `github.com`, `developer.mozilla.org`, `reddit.com`, `youtube.com`, `en.wikipedia.org/wiki/Mozilla`), combining live HTTP/HTML inspection with RetroZilla layout & JS test results.

| Site | Observed Symptom | Root Cause | Reduced Test / Card |
| --- | --- | --- | --- |
| `https://example.com/` | Loaded content, but throbber/load previously hung >35 s | Minimal 577 B HTML (1 inline script, 0 CSS links); HTTP/1.1 keep-alive / TLS teardown or subresource completion delay | Existing `rz-net-fetch-headers-cors.htm`; new card `137-http-keepalive-load-completion.txt` |
| `https://github.com/` | Blank / unhydrated | 539 KB HTML with 5 `<script type="module">` bundles, 28 custom elements (`<turbo-frame>`, `<react-app>`), and 37 stylesheets using `@layer` & CSS nesting; Web Components (`attachShadow` / `customElements`) fail (`rz-web-components-test.htm`) | `rzTests/rz-web-components-test.htm` (Card `104`); new card `136-css-at-layer-and-nesting.txt` |
| `https://developer.mozilla.org/en-US/` | Blank / unhydrated | 117 KB HTML with 5 `<script type="module">` scripts, 22 `<mdn-*>` custom elements (`<mdn-button>`, `<mdn-color-theme>`, `<mdn-homepage-search>`), and 20 CSS links using `@layer` / `light-dark()` | `rzTests/rz-web-components-test.htm` (Card `104`); `136-css-at-layer-and-nesting.txt` |
| `https://www.reddit.com/` | Blank / interstitial | Returns an 8.4 KB `shreddit` verification/interstitial shell whose `DOMContentLoaded` `async function()` uses `URLSearchParams`, arrow functions, and `Object.assign` to submit a challenge form (anti-bot gate, not a layout bug) | `rzTests/rz-dom-url-searchparams.htm`, `rzTests/rz-js-async-await.js`; anti-bot interstitial noted as external gate |
| `https://www.youtube.com/` | Blank | 951 KB Polymer/Web Components shell (`<ytd-app>`, `<ytd-masthead>`, 39 scripts); entire UI is mounted via `customElements.define` + Shadow DOM (`attachShadow`), so Web Components failure leaves `<body>` blank | `rzTests/rz-web-components-test.htm` (Card `104`) |
| `https://en.wikipedia.org/wiki/Mozilla` | Mostly unstyled / blank white top fold | (1) `ParseSupportsRule` skipped `@supports` blocks in Vector 2022 CSS (fixed in Card `132`); (2) `nsFlexContainerFrame`/`nsGridContainerFrame` lacked `IsContainingBlock()`, causing `.mw-logo { height: 100% }` to expand to viewport height and push `#firstHeading` below the fold (fixed in Card `135`) | `rzTests/rz-wikipedia-vector-layout.htm` (Card `135`, done) |

## Summary of Actionable Follow-up Cards
1. **Card `104` (in `05-blocked/`):** Fix `rz-web-components-test.htm` (`Script error. (line 0)` on `customElements` / `attachShadow` / `class extends HTMLElement`) — unblocks GitHub, MDN, and YouTube shell mounting.
2. **Card `136` (created in `01-backlog/`):** Support CSS `@layer` cascade/parsing and CSS nesting (`&`) in `nsCSSParser` — unblocks modern GitHub and MDN stylesheets.
3. **Card `137` (created in `01-backlog/`):** Investigate HTTP/1.1 keep-alive / TLS connection teardown causing `onload`/throbber hangs on minimal HTTPS pages like `example.com`.
