# Flexbox donor spike (kanban card 120)

Date: 2026-12-06. Read-only study; no source changes (OWNS: this file only).

## Question

Backport a later Gecko `nsFlexContainerFrame` vs. keep fixing our 1.8.1-era
frame — using the flex reftest score as evidence.

## Evidence: current score

`python3 scripts/run_reftests.py --suite css-flexbox-subset --json out.json`
(40-test fast subset of WPT `css/css-flexbox`, run 2026-12-06 on nightly):

- **11 PASS / 29 FAIL / 0 crash / 0 timeout (81 s wall)**.
- Passing: mostly `align-content-*` (stretch/space-between/space-around/
  flex-start/flex-end/006), `align-baseline.html`, `align-items-005.htm`,
  `align-items-baseline-overflow-non-visible.html`, `align-self-015.html`.
- Failing clusters: `align-self-*` (12), `align-items-*` (8),
  `align-content-*` remainder (6), anonymous-flex-item wrappers (2),
  `anonymous-block` (1).
- Volatility note: `anonymous-block.html` was PASS in the card-111 baseline
  (4/40) and now FAILs — recent flex changes (card 134) trade one case for
  others; the ratchet flagged it as LOST PASS. New-bug card warranted.
- History: card 111 baseline was 4 PASS / 36 FAIL on the same subset;
  targeted fixes since then roughly tripled the pass count.

## Our frame

`layout/generic/nsFlexContainerFrame.cpp` = 735 lines (+ 80-line header).
Single-pass, 2009-era flex algorithm (successor of `display:-moz-box`),
no flex lines, no per-item cached data, cross-axis alignment is the weak
spot — matching the failure clusters above.

## Donor candidates

1. **Modern Gecko** (`../firefox/layout/generic/nsFlexContainerFrame.cpp`,
   present locally): 6763 lines + 701-line header, multi-pass with flex
   lines and cached per-item data. Hard dependencies that **1.8.1 lacks**:
   - frame property tables — `nsIFrame::GetProperty/SetProperty` do not
     exist in 1.8.1 (landed in Gecko 1.9); the donor calls them 13 times
     just for flex item data;
   - `nsFrameList` modern API, `mozilla::LogicalRect` logical geometry,
     `StyleVisibility()` accessors;
   - many `nsLayoutUtils::` helpers that do not exist in 1.8.1
     (`ResolveGapToLength`, `IntrinsicForContainer`,
     `ComputeStretchContentBoxBSize`, `GetFirstLineBaseline`, …);
   - intrinsics APIs (`IntrinsicISize`) far beyond 1.8.1.
   - License: modern Gecko is MPL 2.0-only. Our tree is tri-licensed
     MPL 1.1 / GPL 2.0 / LGPL 2.1; MPL 2.0 is **not** compatible with
     GPL 2.0/LGPL 2.1, so modern donor code cannot legally be merged.
2. **2011–2012 Gecko rewrite** (bug 666041 era, the realistic donor if we
   ever backport): ~1500–2500 lines, still tri-licensed MPL 1.1 — license
   OK — but still requires frame properties, `nsFrameList`, logical-side
   helpers and several `nsLayoutUtils` additions, each a mini-backport of
   its own.

## Effort estimate

- Donor backport (even the 2011 rewrite): frame properties (~1 wk),
  nsLayoutUtils/logical plumbing (~1–2 wks), the frame itself plus
  fallout in `nsContainerFrame`/reflow (~2–4 wks), VC6/C++98 porting pass
  and reftest triage (~1–2 wks). **Total ≈ 5–9 engineer-weeks**, high
  regression risk in a 28k-file tree, and it must stay VC6/Win95-clean.
- Targeted fixes: the 29 failures cluster into 3–4 cross-axis alignment
  groups plus anonymous-item wrapping; card 134-style fixes already moved
  the score 4→11. **Estimated 1–3 days per cluster.**

## Recommendation

**Targeted fixes, not a donor backport.** The donor's hard dependencies
(frame properties above all) plus the MPL 2.0 license wall for the modern
code make backporting disproportionate; the failure distribution shows a
small number of systematic gaps in our frame that are cheaper to fix at
spec level. Re-evaluate only if align-* fixes stall below ~25/40.

## Risks

- Cross-axis fixes touch shared reflow code (as card 134 showed, one fix
  can regress another case — `anonymous-block.html` flipped PASS→FAIL).
  Keep the reftest ratchet on every flex change.
- Win95/VC6: any fix must stay C++98/VC6-clean; no frame properties.
