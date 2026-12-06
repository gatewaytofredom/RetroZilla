# Card 120: Flexbox Donor Evaluation (`nsFlexContainerFrame` vs. Targeted Fixes)

## 1. Current Baseline Evidence
Measured with `xvfb-run -a python3 scripts/run_reftests.py --suite css-flexbox-subset` (40 WPT CSS Flexbox tests from pinned WPT commit `f779e426f86117581394b3e45e7fcbbbf9e6d795`):
- **Score:** 11 PASS, 29 FAIL, 0 BLANK, 0 ERROR, 0 TIMEOUT, 0 CRASH (`total=40`).
- **Observed failure clusters in the subset:**
  - `align-items-003..009`, `align-self-001..013, 016`: many cases rely on `margin` / `margin: auto`, automatic minimum size (§4.5), `flex-wrap` / `align-content`, or `baseline` alignment.
  - `anonymous-flex-item-001`: inline/text runs needing anonymous flex-item block wrapping.

## 2. Option A: Backport Later Gecko `nsFlexContainerFrame`
### Required Gecko APIs Absent in Gecko 1.8.1
1. **Logical layout model:** `mozilla::ReflowInput`, `ReflowOutput`, `WritingMode`, `LogicalSize`, `LogicalMargin`, `GetMinISize()` / `GetPrefISize()`. Gecko 1.8.1 uses physical `nsHTMLReflowState`, `nsHTMLReflowMetrics`, and `NS_REFLOW_CALC_MAX_WIDTH` / `GetMaxWidth`.
2. **Display-list painting:** Modern Gecko uses `nsDisplayListBuilder` and `BuildDisplayList()` for `order` painting, `z-index` stacking contexts on flex items, and overflow clipping. Gecko 1.8.1 uses `nsContainerFrame::Paint()` and `nsIView`.
3. **Style/MFBT/C++17 infrastructure:** `nsStylePosition::mFlex*` logical accessors, `AutoTArray`, `mozilla::Maybe`, `mozilla::Span`, `auto`, lambdas, range-based `for`, `nullptr`, `override`.

### VC6 SP5 Portability & License
- **License:** MPL 2.0 (compatible with RetroZilla's MPL 1.1 / GPL 2.0 / LGPL 2.1 tri-license).
- **VC6 SP5 risk:** Very high. A modern Gecko `nsFlexContainerFrame.cpp` (>3,000 lines) cannot compile on VC6 SP5 without rewriting every logical-axis helper, template, and C++11+ construct back to C++98.
- **Effort estimate:** 4–8 weeks of deep `layout/generic` surgery with high regression risk.

## 3. Option B: Targeted Fixes to RetroZilla's `nsFlexContainerFrame.cpp`
RetroZilla's existing `layout/generic/nsFlexContainerFrame.cpp` (~740 lines) is already VC6-safe C++98, uses native Gecko 1.8.1 `nsHTMLReflowState` / `nsHTMLReflowMetrics` / `nsAutoSpaceManager`, and already passes real-world layouts (lobste.rs, Wikipedia Vector 2022, docs.python.org/3/).

### Remaining Gaps to Address Incrementally
1. **Child margins (Card 119):** Account for `mComputedMargin` in hypothetical/used main & cross sizes and distribute free space to `auto` margins in both axes.
2. **Automatic minimum size (Card 119, CSS Flexbox §4.5):** Measure min-content size (`NS_REFLOW_CALC_MAX_WIDTH` / `mMinWidth`) when `min-width: auto` / `min-height: auto` instead of clamping flex-shrink to 0.
3. **Anonymous block wrapping & `order` painting:** Wrap contiguous inline/text runs in anonymous block frames (or synthetic block boxes) and paint in `order`-sorted order.
4. **Baseline alignment & `align-content`:** Multi-line cross-axis distribution and `align-items: baseline`.

- **Effort estimate:** 3–5 days across 2–3 small, verifiable cards.

## 4. Recommendation
**Choose Option B (targeted fixes to `nsFlexContainerFrame.cpp`).** Backporting a modern Gecko `nsFlexContainerFrame` requires rewriting 1.8.1's entire reflow/display-list/writing-mode architecture and violates VC6 portability without a multi-week effort. Proceed directly to **Card 119** on the existing frame using CSS Flexbox §4.5 / §9 and `../pbrowser/crates/layout/src/flex/` as reference.
