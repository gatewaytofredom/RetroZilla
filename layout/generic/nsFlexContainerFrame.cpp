/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1/GPL 2.0/LGPL 2.1
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * The Original Code is RetroZilla.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

/* RetroZilla (card 087): CSS Flexbox container frame. */

#include "nsFlexContainerFrame.h"
#include "nsPresContext.h"
#include "nsHTMLReflowState.h"
#include "nsHTMLReflowMetrics.h"
#include "nsITextContent.h"
#include "nsIContent.h"
#include "nsStyleContext.h"
#include "nsStyleConsts.h"
#include "nsCSSValue.h"
#include "nsIAtom.h"
#include "nsVoidArray.h"
#include "nsLayoutAtoms.h"
#include "nsSpaceManager.h"

struct RZFlexItem {
  nsIFrame*            frame;
  nsHTMLReflowState*   reflowState;
  nsHTMLReflowMetrics* metrics;
  PRInt32              order;
  float                flexGrow;
  float                flexShrink;
  PRUint8              alignSelf;
  nscoord              baseMain;
  nscoord              hypoMain;
  nscoord              minMain;
  nscoord              maxMain;
  nscoord              marginMainStart;
  nscoord              marginMainEnd;
  nscoord              marginCrossStart;
  nscoord              marginCrossEnd;
  PRBool               marginMainStartAuto;
  PRBool               marginMainEndAuto;
  PRBool               marginCrossStartAuto;
  PRBool               marginCrossEndAuto;
  PRBool               needsReflow;
  nscoord              targetMain;
  nscoord              crossSize;
  nscoord              mainBP;
  nscoord              crossBP;
  PRBool               frozen;
  PRBool               crossAuto;
};

struct RZFlexLine {
  PRInt32 startIdx;
  PRInt32 count;
  nscoord crossSize;
  nscoord crossPos;
};

static nscoord
RZFlexResolveGap(nsPresContext* aPresContext, const nsCSSValue& aValue,
                 nscoord aAvailable, PRBool aAvailableDefinite)
{
  float scale = aPresContext->ScaledPixelsToTwips();
  if (eCSSUnit_Pixel == aValue.GetUnit()) {
    return NSFloatPixelsToTwips(aValue.GetFloatValue(), scale);
  }
  if (eCSSUnit_Percent == aValue.GetUnit() && aAvailableDefinite) {
    return (nscoord)((float)aAvailable * aValue.GetPercentValue());
  }
  if (aValue.IsLengthUnit()) {
    return aValue.GetLengthTwips();
  }
  return 0;
}

static nscoord
RZResolveFlexMargin(const nsStyleCoord& aCoord,
                    nscoord aWidthAvail,
                    PRBool aWidthDefinite,
                    PRBool& aIsAuto)
{
  aIsAuto = PR_FALSE;
  nsStyleUnit u = aCoord.GetUnit();
  if (u == eStyleUnit_Auto) {
    aIsAuto = PR_TRUE;
    return 0;
  }
  if (u == eStyleUnit_Coord) {
    return aCoord.GetCoordValue();
  }
  if (u == eStyleUnit_Percent) {
    return aWidthDefinite
      ? NSToCoordRound(aCoord.GetPercentValue() * (float)aWidthAvail)
      : 0;
  }
  return 0;
}

static nscoord
RZResolveFlexCoord(const nsStyleCoord& aCoord, nscoord aAvailable,
                   PRBool aAvailableDefinite, nscoord aFallback)
{
  nsStyleUnit unit = aCoord.GetUnit();
  if (eStyleUnit_Coord == unit) {
    return aCoord.GetCoordValue();
  }
  if (eStyleUnit_Percent == unit && aAvailableDefinite) {
    return (nscoord)((float)aAvailable * aCoord.GetPercentValue());
  }
  return aFallback;
}

nsFlexContainerFrame::nsFlexContainerFrame()
  : nsHTMLContainerFrame()
{
}

nsFlexContainerFrame::~nsFlexContainerFrame()
{
}

nsresult
NS_NewFlexContainerFrame(nsIPresShell* aPresShell, nsIFrame** aNewFrame)
{
  NS_PRECONDITION(aNewFrame, "null OUT ptr");
  nsFlexContainerFrame* it = new (aPresShell) nsFlexContainerFrame();
  if (!it) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  *aNewFrame = it;
  return NS_OK;
}

nsIAtom*
nsFlexContainerFrame::GetType() const
{
  return nsLayoutAtoms::blockFrame;
}

#ifdef DEBUG
NS_IMETHODIMP
nsFlexContainerFrame::GetFrameName(nsString& aResult) const
{
  return MakeFrameName(NS_LITERAL_STRING("FlexContainer"), aResult);
}
#endif

NS_IMETHODIMP
nsFlexContainerFrame::Reflow(nsPresContext*          aPresContext,
                             nsHTMLReflowMetrics&     aDesiredSize,
                             const nsHTMLReflowState& aReflowState,
                             nsReflowStatus&          aStatus)
{
  DISPLAY_REFLOW(aPresContext, this, aReflowState, aDesiredSize, aStatus);
  aStatus = NS_FRAME_COMPLETE;
  mState &= ~NS_FRAME_HAS_DIRTY_CHILDREN;

  nsAutoSpaceManager autoSpaceManager(NS_CONST_CAST(nsHTMLReflowState&, aReflowState));
  if (NS_FAILED(autoSpaceManager.CreateSpaceManagerFor(aPresContext, this))) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  const nsStylePosition* pos = GetStylePosition();
  PRUint8 dir = pos->mFlexDirection;
  PRBool isRow = (dir == NS_STYLE_FLEX_DIRECTION_ROW ||
                  dir == NS_STYLE_FLEX_DIRECTION_ROW_REVERSE);
  PRBool isReverse = (dir == NS_STYLE_FLEX_DIRECTION_ROW_REVERSE ||
                      dir == NS_STYLE_FLEX_DIRECTION_COLUMN_REVERSE);
  PRUint8 wrapMode = pos->mFlexWrap;
  PRBool isWrap = (wrapMode == NS_STYLE_FLEX_WRAP_WRAP ||
                   wrapMode == NS_STYLE_FLEX_WRAP_WRAP_REVERSE);
  PRBool isWrapReverse = (wrapMode == NS_STYLE_FLEX_WRAP_WRAP_REVERSE);

  nscoord bpLeft = aReflowState.mComputedBorderPadding.left;
  nscoord bpTop  = aReflowState.mComputedBorderPadding.top;

  nscoord availW = aReflowState.mComputedWidth;
  PRBool widthDefinite = (availW != NS_UNCONSTRAINEDSIZE);
  if (!widthDefinite) {
    availW = aReflowState.availableWidth -
             aReflowState.mComputedBorderPadding.LeftRight();
    if (availW < 0) availW = 0;
  }
  nscoord availH = aReflowState.mComputedHeight;
  PRBool heightDefinite = (availH != NS_UNCONSTRAINEDSIZE);

  nscoord mainAvail = isRow ? availW : availH;
  PRBool mainDefinite = isRow ? widthDefinite : heightDefinite;
  nscoord crossAvail = isRow ? availH : availW;
  PRBool crossDefinite = isRow ? heightDefinite : widthDefinite;

  const nsCSSValue& rowGapVal =
    (pos->mRowGap.GetUnit() != eCSSUnit_Null) ? pos->mRowGap : pos->mGap;
  const nsCSSValue& colGapVal =
    (pos->mColumnGap.GetUnit() != eCSSUnit_Null) ? pos->mColumnGap : pos->mGap;
  nscoord rowGap = RZFlexResolveGap(aPresContext, rowGapVal, availH, heightDefinite);
  nscoord colGap = RZFlexResolveGap(aPresContext, colGapVal, availW, widthDefinite);
  nscoord mainGap = isRow ? colGap : rowGap;
  nscoord crossGap = isRow ? rowGap : colGap;

  // Step 1: Collect and measure in-flow child frames
  nsVoidArray items;
  nsIFrame* child;
  for (child = mFrames.FirstChild(); child; child = child->GetNextSibling()) {
    if (child->GetType() == nsLayoutAtoms::textFrame) {
      nsCOMPtr<nsITextContent> textContent(do_QueryInterface(child->GetContent()));
      if (textContent && textContent->IsOnlyWhitespace()) {
        continue;
      }
    }
    RZFlexItem* it = new RZFlexItem();
    if (!it) continue;
    it->frame = child;
    const nsStylePosition* cpos = child->GetStylePosition();
    it->order = cpos->mOrder;
    it->flexGrow = cpos->mFlexGrow;
    it->flexShrink = cpos->mFlexShrink;
    it->alignSelf = (cpos->mAlignSelf == NS_STYLE_ALIGN_SELF_AUTO)
                    ? pos->mAlignItems
                    : cpos->mAlignSelf;
    // Map ALIGN_ITEMS_* to ALIGN_SELF_* values if inherited from mAlignItems
    if (cpos->mAlignSelf == NS_STYLE_ALIGN_SELF_AUTO) {
      switch (pos->mAlignItems) {
        case NS_STYLE_ALIGN_ITEMS_STRETCH:    it->alignSelf = NS_STYLE_ALIGN_SELF_STRETCH; break;
        case NS_STYLE_ALIGN_ITEMS_FLEX_START: it->alignSelf = NS_STYLE_ALIGN_SELF_FLEX_START; break;
        case NS_STYLE_ALIGN_ITEMS_FLEX_END:   it->alignSelf = NS_STYLE_ALIGN_SELF_FLEX_END; break;
        case NS_STYLE_ALIGN_ITEMS_CENTER:     it->alignSelf = NS_STYLE_ALIGN_SELF_CENTER; break;
        case NS_STYLE_ALIGN_ITEMS_BASELINE:   it->alignSelf = NS_STYLE_ALIGN_SELF_BASELINE; break;
        default:                              it->alignSelf = NS_STYLE_ALIGN_SELF_FLEX_START; break;
      }
    }

    const nsStyleCoord& basis = cpos->mFlexBasis;
    const nsStyleCoord& mainSizeProp = isRow ? cpos->mWidth : cpos->mHeight;
    PRBool autoRowMeasure = isRow &&
      (basis.GetUnit() == eStyleUnit_Auto || basis.GetUnit() == eStyleUnit_Null) &&
      (mainSizeProp.GetUnit() == eStyleUnit_Auto || mainSizeProp.GetUnit() == eStyleUnit_Null);

    nsHTMLReflowState* childRS =
      new nsHTMLReflowState(aPresContext, aReflowState, child,
                            nsSize(autoRowMeasure ? NS_UNCONSTRAINEDSIZE : availW,
                                   NS_UNCONSTRAINEDSIZE));
    if (autoRowMeasure && childRS) {
      childRS->mComputedWidth = NS_UNCONSTRAINEDSIZE;
    }
    nsHTMLReflowMetrics* childMetrics =
      new nsHTMLReflowMetrics(isRow);
    if (autoRowMeasure && childMetrics) {
      childMetrics->mFlags |= NS_REFLOW_CALC_MAX_WIDTH;
    }
    if (!childRS || !childMetrics) {
      delete childRS;
      delete childMetrics;
      delete it;
      continue;
    }

    it->mainBP = isRow ? childRS->mComputedBorderPadding.LeftRight()
                       : childRS->mComputedBorderPadding.TopBottom();
    it->crossBP = isRow ? childRS->mComputedBorderPadding.TopBottom()
                        : childRS->mComputedBorderPadding.LeftRight();

    nsReflowStatus childStatus = NS_FRAME_COMPLETE;
    ReflowChild(child, aPresContext, *childMetrics, *childRS, 0, 0, 0, childStatus);
    FinishReflowChild(child, aPresContext, childRS, *childMetrics, 0, 0, NS_FRAME_NO_MOVE_FRAME);

    it->reflowState = childRS;
    it->metrics = childMetrics;

    // Determine flex base size (border-box along main axis)
    nscoord measuredMain = isRow ? childMetrics->width : childMetrics->height;
    if (autoRowMeasure && childMetrics->mMaximumWidth > 0 &&
        childMetrics->mMaximumWidth < measuredMain) {
      measuredMain = childMetrics->mMaximumWidth;
    }
    if (basis.GetUnit() == eStyleUnit_Coord) {
      it->baseMain = basis.GetCoordValue() +
        ((cpos->mBoxSizing == NS_STYLE_BOX_SIZING_BORDER) ? 0 : it->mainBP);
    } else if (basis.GetUnit() == eStyleUnit_Percent && mainDefinite) {
      it->baseMain = (nscoord)((float)mainAvail * basis.GetPercentValue()) +
        ((cpos->mBoxSizing == NS_STYLE_BOX_SIZING_BORDER) ? 0 : it->mainBP);
    } else if (mainSizeProp.GetUnit() == eStyleUnit_Coord) {
      it->baseMain = mainSizeProp.GetCoordValue() +
        ((cpos->mBoxSizing == NS_STYLE_BOX_SIZING_BORDER) ? 0 : it->mainBP);
    } else if (mainSizeProp.GetUnit() == eStyleUnit_Percent && mainDefinite) {
      it->baseMain = (nscoord)((float)mainAvail * mainSizeProp.GetPercentValue()) +
        ((cpos->mBoxSizing == NS_STYLE_BOX_SIZING_BORDER) ? 0 : it->mainBP);
    } else {
      it->baseMain = measuredMain;
    }

    /* RetroZilla (card 119): resolve fixed and auto margins in both axes
       directly from nsStyleMargin (avoiding nsHTMLReflowState's block
       over-constraint mComputedMargin.right adjustment). */
    const nsStyleMargin* cmarg = child->GetStyleMargin();
    PRBool leftAuto = PR_FALSE, rightAuto = PR_FALSE;
    PRBool topAuto = PR_FALSE, bottomAuto = PR_FALSE;
    nsStyleCoord mc;
    nscoord mLeft = RZResolveFlexMargin(cmarg->mMargin.GetLeft(mc), availW, widthDefinite, leftAuto);
    nscoord mRight = RZResolveFlexMargin(cmarg->mMargin.GetRight(mc), availW, widthDefinite, rightAuto);
    nscoord mTop = RZResolveFlexMargin(cmarg->mMargin.GetTop(mc), availW, widthDefinite, topAuto);
    nscoord mBottom = RZResolveFlexMargin(cmarg->mMargin.GetBottom(mc), availW, widthDefinite, bottomAuto);
    if (isRow) {
      it->marginMainStart = isReverse ? mRight : mLeft;
      it->marginMainStartAuto = isReverse ? rightAuto : leftAuto;
      it->marginMainEnd = isReverse ? mLeft : mRight;
      it->marginMainEndAuto = isReverse ? leftAuto : rightAuto;
      it->marginCrossStart = mTop;
      it->marginCrossStartAuto = topAuto;
      it->marginCrossEnd = mBottom;
      it->marginCrossEndAuto = bottomAuto;
    } else {
      it->marginMainStart = isReverse ? mBottom : mTop;
      it->marginMainStartAuto = isReverse ? bottomAuto : topAuto;
      it->marginMainEnd = isReverse ? mTop : mBottom;
      it->marginMainEndAuto = isReverse ? topAuto : bottomAuto;
      it->marginCrossStart = mLeft;
      it->marginCrossStartAuto = leftAuto;
      it->marginCrossEnd = mRight;
      it->marginCrossEndAuto = rightAuto;
    }

    const nsStyleCoord& minMainProp = isRow ? cpos->mMinWidth : cpos->mMinHeight;
    const nsStyleCoord& maxMainProp = isRow ? cpos->mMaxWidth : cpos->mMaxHeight;
    it->maxMain = RZResolveFlexCoord(maxMainProp, mainAvail, mainDefinite, NS_MAXSIZE);
    if (maxMainProp.GetUnit() != eStyleUnit_Null &&
        it->maxMain < NS_MAXSIZE &&
        cpos->mBoxSizing != NS_STYLE_BOX_SIZING_BORDER) {
      it->maxMain += it->mainBP;
    }

    it->needsReflow = PR_FALSE;
    it->minMain = RZResolveFlexCoord(minMainProp, mainAvail, mainDefinite, 0);
    if (minMainProp.GetUnit() != eStyleUnit_Null &&
        minMainProp.GetUnit() != eStyleUnit_Auto) {
      if (cpos->mBoxSizing != NS_STYLE_BOX_SIZING_BORDER) {
        it->minMain += it->mainBP;
      }
    } else if ((isRow ? child->GetStyleDisplay()->mOverflowX
                      : child->GetStyleDisplay()->mOverflowY) == NS_STYLE_OVERFLOW_VISIBLE) {
      /* CSS Flexbox 4.5 automatic minimum size */
      nscoord contentMin;
      if (isRow) {
        if (childRS->mComputedWidth != NS_UNCONSTRAINEDSIZE &&
            mainSizeProp.GetUnit() == eStyleUnit_Coord &&
            !(child->GetStateBits() & NS_FRAME_REPLACED_ELEMENT)) {
          /* Probe unconstrained width so styled width does not mask min-content. */
          nsSize probeAvail(NS_UNCONSTRAINEDSIZE,
                            heightDefinite ? availH : NS_UNCONSTRAINEDSIZE);
          nsHTMLReflowState probeRS(aPresContext, aReflowState, child, probeAvail);
          probeRS.mComputedWidth = NS_UNCONSTRAINEDSIZE;
          nsHTMLReflowMetrics probeMetrics(PR_TRUE);
          nsReflowStatus probeStatus = NS_FRAME_COMPLETE;
          child->AddStateBits(NS_FRAME_IS_DIRTY);
          ReflowChild(child, aPresContext, probeMetrics, probeRS, 0, 0, 0, probeStatus);
          FinishReflowChild(child, aPresContext, &probeRS, probeMetrics, 0, 0, NS_FRAME_NO_MOVE_FRAME);
          contentMin = probeMetrics.mMaxElementWidth;
          it->needsReflow = PR_TRUE;
        } else {
          contentMin = childMetrics->mMaxElementWidth;
        }
      } else {
        if (childRS->mComputedHeight != NS_UNCONSTRAINEDSIZE &&
            !(child->GetStateBits() & NS_FRAME_REPLACED_ELEMENT)) {
          /* Probe unconstrained height so styled height does not mask content height. */
          nsSize probeAvail(availW, NS_UNCONSTRAINEDSIZE);
          nsHTMLReflowState probeRS(aPresContext, aReflowState, child, probeAvail);
          probeRS.mComputedHeight = NS_UNCONSTRAINEDSIZE;
          nsHTMLReflowMetrics probeMetrics(PR_FALSE);
          nsReflowStatus probeStatus = NS_FRAME_COMPLETE;
          child->AddStateBits(NS_FRAME_IS_DIRTY);
          ReflowChild(child, aPresContext, probeMetrics, probeRS, 0, 0, 0, probeStatus);
          FinishReflowChild(child, aPresContext, &probeRS, probeMetrics, 0, 0, NS_FRAME_NO_MOVE_FRAME);
          contentMin = probeMetrics.height;
          it->needsReflow = PR_TRUE;
        } else {
          contentMin = childMetrics->height;
        }
      }
      nscoord specBound = it->maxMain;
      if (mainSizeProp.GetUnit() != eStyleUnit_Null &&
          mainSizeProp.GetUnit() != eStyleUnit_Auto) {
        nscoord specSize = RZResolveFlexCoord(mainSizeProp, mainAvail, mainDefinite, NS_MAXSIZE);
        if (specSize < NS_MAXSIZE && cpos->mBoxSizing != NS_STYLE_BOX_SIZING_BORDER) {
          specSize += it->mainBP;
        }
        if (specSize < specBound) specBound = specSize;
      }
      it->minMain = PR_MIN(contentMin, specBound);
      if (it->minMain < 0) it->minMain = 0;
    }
    if (it->maxMain < it->minMain) it->maxMain = it->minMain;

    it->hypoMain = it->baseMain;
    if (it->hypoMain < it->minMain) it->hypoMain = it->minMain;
    if (it->hypoMain > it->maxMain) it->hypoMain = it->maxMain;
    it->targetMain = it->hypoMain;
    it->frozen = PR_FALSE;

    const nsStyleCoord& crossSizeProp = isRow ? cpos->mHeight : cpos->mWidth;
    it->crossAuto = (crossSizeProp.GetUnit() == eStyleUnit_Auto ||
                     crossSizeProp.GetUnit() == eStyleUnit_Null);
    it->crossSize = isRow ? childMetrics->height : childMetrics->width;

    items.AppendElement(it);
  }

  PRInt32 nItems = items.Count();
  PRInt32 i, j;

  // Step 2: Stable sort by CSS order
  for (i = 1; i < nItems; ++i) {
    RZFlexItem* key = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(i));
    j = i - 1;
    while (j >= 0) {
      RZFlexItem* cur = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(j));
      if (cur->order <= key->order) break;
      items.ReplaceElementAt(cur, j + 1);
      --j;
    }
    items.ReplaceElementAt(key, j + 1);
  }

  // Step 3: Partition into flex lines
  nsVoidArray lines;
  if (nItems > 0) {
    PRInt32 lineStart = 0;
    nscoord lineSum = 0;
    for (i = 0; i < nItems; ++i) {
      RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(i));
      nscoord itemMarginMain = it->marginMainStart + it->marginMainEnd;
      nscoord needed = it->hypoMain + itemMarginMain + (i > lineStart ? mainGap : 0);
      if (isWrap && mainDefinite && i > lineStart &&
          lineSum + needed > mainAvail) {
        RZFlexLine* ln = new RZFlexLine();
        ln->startIdx = lineStart;
        ln->count = i - lineStart;
        ln->crossSize = 0;
        ln->crossPos = 0;
        lines.AppendElement(ln);
        lineStart = i;
        lineSum = it->hypoMain + itemMarginMain;
      } else {
        lineSum += needed;
      }
    }
    RZFlexLine* lastLn = new RZFlexLine();
    lastLn->startIdx = lineStart;
    lastLn->count = nItems - lineStart;
    lastLn->crossSize = 0;
    lastLn->crossPos = 0;
    lines.AppendElement(lastLn);
  }

  PRInt32 nLines = lines.Count();
  PRInt32 lIdx;

  // Step 4: Resolve flexible lengths per line
  for (lIdx = 0; lIdx < nLines; ++lIdx) {
    RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(lIdx));
    nscoord gapTotal = mainGap * (ln->count - 1);
    nscoord hypoSum = 0;
    for (i = 0; i < ln->count; ++i) {
      RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
      it->targetMain = it->hypoMain;
      it->frozen = PR_FALSE;
      hypoSum += it->hypoMain + it->marginMainStart + it->marginMainEnd;
    }

    if (mainDefinite) {
      nscoord initialFree = mainAvail - gapTotal - hypoSum;
      PRBool growing = (initialFree > 0);
      for (i = 0; i < ln->count; ++i) {
        RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
        float factor = growing ? it->flexGrow : it->flexShrink;
        if (factor <= 0.0f) {
          it->frozen = PR_TRUE;
        }
      }

      for (PRInt32 iter = 0; iter < ln->count + 1; ++iter) {
        nscoord used = gapTotal;
        float totalFactor = 0.0f;
        PRInt32 unfrozenCount = 0;
        for (i = 0; i < ln->count; ++i) {
          RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
          if (it->frozen) {
            used += it->targetMain + it->marginMainStart + it->marginMainEnd;
          } else {
            used += it->baseMain + it->marginMainStart + it->marginMainEnd;
            totalFactor += growing
              ? it->flexGrow
              : (it->flexShrink * (float)(it->baseMain > 0 ? it->baseMain : 1));
            ++unfrozenCount;
          }
        }
        if (unfrozenCount == 0 || totalFactor <= 0.0f) break;

        nscoord remFree = mainAvail - used;
        if (growing && remFree < 0) remFree = 0;
        if (!growing && remFree > 0) remFree = 0;

        PRBool anyClamped = PR_FALSE;
        for (i = 0; i < ln->count; ++i) {
          RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
          if (it->frozen) continue;
          float w = growing
            ? it->flexGrow
            : (it->flexShrink * (float)(it->baseMain > 0 ? it->baseMain : 1));
          nscoord proposed = it->baseMain + (nscoord)((float)remFree * (w / totalFactor));
          if (proposed < it->minMain) {
            it->targetMain = it->minMain;
            it->frozen = PR_TRUE;
            anyClamped = PR_TRUE;
          } else if (proposed > it->maxMain) {
            it->targetMain = it->maxMain;
            it->frozen = PR_TRUE;
            anyClamped = PR_TRUE;
          } else {
            it->targetMain = proposed;
          }
        }
        if (!anyClamped) break;
      }
    }

    // Re-measure items with resolved main size to get cross sizes
    nscoord lineCross = 0;
    for (i = 0; i < ln->count; ++i) {
      RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
      nscoord prevMain = isRow ? it->metrics->width : it->metrics->height;
      if (it->needsReflow || it->targetMain != prevMain) {
        nsSize avail2(availW, heightDefinite ? availH : NS_UNCONSTRAINEDSIZE);
        nsHTMLReflowState rs2(aPresContext, aReflowState, it->frame, avail2);
        rs2.reason = eReflowReason_Resize;
        if (isRow) {
          nscoord contentW = it->targetMain - it->mainBP;
          if (contentW < 0) contentW = 0;
          rs2.mComputedWidth = contentW;
          rs2.availableWidth = it->targetMain;
        } else {
          nscoord contentH = it->targetMain - it->mainBP;
          if (contentH < 0) contentH = 0;
          rs2.mComputedHeight = contentH;
          rs2.availableHeight = it->targetMain;
        }
        it->frame->AddStateBits(NS_FRAME_IS_DIRTY);
        nsReflowStatus st = NS_FRAME_COMPLETE;
        ReflowChild(it->frame, aPresContext, *it->metrics, rs2, 0, 0, 0, st);
        FinishReflowChild(it->frame, aPresContext, &rs2, *it->metrics, 0, 0, NS_FRAME_NO_MOVE_FRAME);
        it->needsReflow = PR_FALSE;
      }
      it->crossSize = isRow ? it->metrics->height : it->metrics->width;
      nscoord itemCrossOuter = it->crossSize + it->marginCrossStart + it->marginCrossEnd;
      if (itemCrossOuter > lineCross) {
        lineCross = itemCrossOuter;
      }
    }
    ln->crossSize = lineCross;
  }

  // Step 5: Cross-axis line sizing and align-content
  nscoord totalLineCross = crossGap * (nLines > 0 ? nLines - 1 : 0);
  for (lIdx = 0; lIdx < nLines; ++lIdx) {
    RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(lIdx));
    totalLineCross += ln->crossSize;
  }
  if (nLines == 1 && crossDefinite) {
    RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(0));
    if (crossAvail > ln->crossSize) {
      ln->crossSize = crossAvail;
      totalLineCross = crossAvail;
    }
  }

  nscoord crossFree = crossDefinite ? (crossAvail - totalLineCross) : 0;
  if (crossFree < 0) crossFree = 0;
  nscoord crossCursor = 0;
  nscoord crossExtraGap = 0;

  if (nLines > 1 && crossFree > 0) {
    switch (pos->mAlignContent) {
      case NS_STYLE_ALIGN_CONTENT_FLEX_END:
        crossCursor = crossFree;
        break;
      case NS_STYLE_ALIGN_CONTENT_CENTER:
        crossCursor = crossFree / 2;
        break;
      case NS_STYLE_ALIGN_CONTENT_SPACE_BETWEEN:
        crossExtraGap = crossFree / (nLines - 1);
        break;
      case NS_STYLE_ALIGN_CONTENT_SPACE_AROUND:
        crossExtraGap = crossFree / nLines;
        crossCursor = crossExtraGap / 2;
        break;
      case NS_STYLE_ALIGN_CONTENT_SPACE_EVENLY:
        crossExtraGap = crossFree / (nLines + 1);
        crossCursor = crossExtraGap;
        break;
      case NS_STYLE_ALIGN_CONTENT_STRETCH:
        for (lIdx = 0; lIdx < nLines; ++lIdx) {
          RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(lIdx));
          ln->crossSize += crossFree / nLines;
        }
        break;
      default:
        break;
    }
  }

  for (lIdx = 0; lIdx < nLines; ++lIdx) {
    PRInt32 orderIdx = isWrapReverse ? (nLines - 1 - lIdx) : lIdx;
    RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(orderIdx));
    ln->crossPos = crossCursor;
    crossCursor += ln->crossSize + crossGap + crossExtraGap;
  }

  // Step 6: Position every child along main & cross axes and FinishReflowChild
  nscoord maxLineMain = 0;
  for (lIdx = 0; lIdx < nLines; ++lIdx) {
    RZFlexLine* ln = NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(lIdx));
    nscoord lineMainUsed = mainGap * (ln->count - 1);
    PRInt32 autoMainCount = 0;
    for (i = 0; i < ln->count; ++i) {
      RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
      lineMainUsed += it->targetMain + it->marginMainStart + it->marginMainEnd;
      if (it->marginMainStartAuto) ++autoMainCount;
      if (it->marginMainEndAuto) ++autoMainCount;
    }
    if (lineMainUsed > maxLineMain) maxLineMain = lineMainUsed;

    nscoord containerMain = mainDefinite ? mainAvail : lineMainUsed;
    nscoord mainFree = containerMain - lineMainUsed;
    if (autoMainCount > 0 && mainFree > 0) {
      nscoord perAuto = mainFree / autoMainCount;
      for (i = 0; i < ln->count; ++i) {
        RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + i));
        if (it->marginMainStartAuto) it->marginMainStart += perAuto;
        if (it->marginMainEndAuto) it->marginMainEnd += perAuto;
      }
      mainFree = 0;
    }
    if (mainFree < 0) mainFree = 0;

    nscoord mainStart = 0;
    nscoord mainExtraGap = 0;
    switch (pos->mJustifyContent) {
      case NS_STYLE_JUSTIFY_CONTENT_FLEX_END:
      case NS_STYLE_JUSTIFY_CONTENT_END:
        mainStart = mainFree;
        break;
      case NS_STYLE_JUSTIFY_CONTENT_CENTER:
        mainStart = mainFree / 2;
        break;
      case NS_STYLE_JUSTIFY_CONTENT_SPACE_BETWEEN:
        if (ln->count > 1) mainExtraGap = mainFree / (ln->count - 1);
        break;
      case NS_STYLE_JUSTIFY_CONTENT_SPACE_AROUND:
        mainExtraGap = mainFree / ln->count;
        mainStart = mainExtraGap / 2;
        break;
      case NS_STYLE_JUSTIFY_CONTENT_SPACE_EVENLY:
        mainExtraGap = mainFree / (ln->count + 1);
        mainStart = mainExtraGap;
        break;
      default:
        break;
    }

    nscoord mainCursor = mainStart;
    for (i = 0; i < ln->count; ++i) {
      PRInt32 itemPosIdx = isReverse ? (ln->count - 1 - i) : i;
      RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(ln->startIdx + itemPosIdx));

      nscoord itemCross = it->crossSize;
      nscoord crossOffset = it->marginCrossStart;
      nsSize avail3(availW, heightDefinite ? availH : NS_UNCONSTRAINEDSIZE);
      nsHTMLReflowState rs3(aPresContext, aReflowState, it->frame, avail3);
      rs3.reason = eReflowReason_Resize;
      if (isRow) {
        nscoord cw = it->targetMain - it->mainBP;
        if (cw < 0) cw = 0;
        rs3.mComputedWidth = cw;
        rs3.availableWidth = it->targetMain;
      } else {
        nscoord ch = it->targetMain - it->mainBP;
        if (ch < 0) ch = 0;
        rs3.mComputedHeight = ch;
        rs3.availableHeight = it->targetMain;
      }
      if (it->alignSelf == NS_STYLE_ALIGN_SELF_STRETCH && it->crossAuto &&
          !it->marginCrossStartAuto && !it->marginCrossEndAuto) {
        const nsStylePosition* cpos = it->frame->GetStylePosition();
        const nsStyleCoord& minCrossProp = isRow ? cpos->mMinHeight : cpos->mMinWidth;
        const nsStyleCoord& maxCrossProp = isRow ? cpos->mMaxHeight : cpos->mMaxWidth;
        nscoord minCross = RZResolveFlexCoord(minCrossProp, crossAvail, crossDefinite, 0);
        nscoord maxCross = RZResolveFlexCoord(maxCrossProp, crossAvail, crossDefinite, NS_MAXSIZE);
        if (minCrossProp.GetUnit() != eStyleUnit_Null &&
            cpos->mBoxSizing != NS_STYLE_BOX_SIZING_BORDER &&
            minCrossProp.GetUnit() != eStyleUnit_Auto) {
          minCross += it->crossBP;
        }
        if (maxCrossProp.GetUnit() != eStyleUnit_Null &&
            maxCross < NS_MAXSIZE &&
            cpos->mBoxSizing != NS_STYLE_BOX_SIZING_BORDER) {
          maxCross += it->crossBP;
        }
        if (maxCross < minCross) maxCross = minCross;
        itemCross = ln->crossSize - it->marginCrossStart - it->marginCrossEnd;
        if (itemCross < minCross) itemCross = minCross;
        if (itemCross > maxCross) itemCross = maxCross;
        if (isRow) {
          nscoord ch = itemCross - it->crossBP;
          if (ch < 0) ch = 0;
          rs3.mComputedHeight = ch;
        } else {
          nscoord cw = itemCross - it->crossBP;
          if (cw < 0) cw = 0;
          rs3.mComputedWidth = cw;
        }
      } else {
        nscoord crossFree = ln->crossSize - (itemCross + it->marginCrossStart + it->marginCrossEnd);
        crossOffset = it->marginCrossStart;
        if (it->marginCrossStartAuto || it->marginCrossEndAuto) {
          if (crossFree > 0) {
            if (it->marginCrossStartAuto && it->marginCrossEndAuto) {
              crossOffset += crossFree / 2;
            } else if (it->marginCrossStartAuto) {
              crossOffset += crossFree;
            }
          }
        } else if (it->alignSelf == NS_STYLE_ALIGN_SELF_CENTER) {
          crossOffset += crossFree / 2;
        } else if (it->alignSelf == NS_STYLE_ALIGN_SELF_FLEX_END ||
                   it->alignSelf == NS_STYLE_ALIGN_SELF_END) {
          crossOffset += crossFree;
        }
      }

      nscoord itemMainPos = mainCursor + it->marginMainStart;
      nscoord x = bpLeft + (isRow ? itemMainPos : (ln->crossPos + crossOffset));
      nscoord y = bpTop  + (isRow ? (ln->crossPos + crossOffset) : itemMainPos);

      nscoord curMain = isRow ? it->metrics->width : it->metrics->height;
      nscoord curCross = isRow ? it->metrics->height : it->metrics->width;
      PRBool needResize = it->needsReflow || (it->targetMain != curMain) ||
        (it->alignSelf == NS_STYLE_ALIGN_SELF_STRETCH && it->crossAuto &&
         !it->marginCrossStartAuto && !it->marginCrossEndAuto && itemCross != curCross);
      if (needResize) {
        it->frame->AddStateBits(NS_FRAME_IS_DIRTY);
        nsReflowStatus st = NS_FRAME_COMPLETE;
        ReflowChild(it->frame, aPresContext, *it->metrics, rs3,
                    x, y, 0, st);
        FinishReflowChild(it->frame, aPresContext, &rs3, *it->metrics,
                          x, y, 0);
      } else {
        it->frame->SetPosition(nsPoint(x, y));
        nsContainerFrame::PositionFrameView(it->frame);
      }

      mainCursor += it->marginMainStart + it->targetMain + it->marginMainEnd + mainGap + mainExtraGap;
    }
  }

  nscoord contentW = isRow ? (widthDefinite ? availW : maxLineMain)
                           : (widthDefinite ? availW : totalLineCross);
  nscoord contentH = isRow ? (heightDefinite ? availH : totalLineCross)
                           : (heightDefinite ? availH : maxLineMain);
  aDesiredSize.width = contentW + aReflowState.mComputedBorderPadding.LeftRight();
  aDesiredSize.height = contentH + aReflowState.mComputedBorderPadding.TopBottom();
  aDesiredSize.ascent = aDesiredSize.height;
  aDesiredSize.descent = 0;
  aDesiredSize.mOverflowArea.SetRect(0, 0, aDesiredSize.width, aDesiredSize.height);
  for (i = 0; i < nItems; ++i) {
    RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(i));
    nsRect childOverflow = it->metrics->mOverflowArea + it->frame->GetPosition();
    aDesiredSize.mOverflowArea.UnionRect(aDesiredSize.mOverflowArea, childOverflow);
  }

  for (i = 0; i < nItems; ++i) {
    RZFlexItem* it = NS_STATIC_CAST(RZFlexItem*, items.ElementAt(i));
    delete it->reflowState;
    delete it->metrics;
    delete it;
  }
  for (lIdx = 0; lIdx < nLines; ++lIdx) {
    delete NS_STATIC_CAST(RZFlexLine*, lines.ElementAt(lIdx));
  }
  return NS_OK;
}

NS_IMETHODIMP
nsFlexContainerFrame::AppendFrames(nsIAtom*  aListName,
                                   nsIFrame* aFrameList)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aFrameList) {
    mFrames.AppendFrames(this, aFrameList);
    nsPresContext* pc = GetPresContext();
    if (pc && pc->PresShell()) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsFlexContainerFrame::InsertFrames(nsIAtom*  aListName,
                                   nsIFrame* aPrevFrame,
                                   nsIFrame* aFrameList)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aFrameList) {
    mFrames.InsertFrames(this, aPrevFrame, aFrameList);
    nsPresContext* pc = GetPresContext();
    if (pc && pc->PresShell()) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsFlexContainerFrame::RemoveFrame(nsIAtom*  aListName,
                                  nsIFrame* aOldFrame)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aOldFrame) {
    mFrames.DestroyFrame(GetPresContext(), aOldFrame);
    nsPresContext* pc = GetPresContext();
    if (pc && pc->PresShell()) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsFlexContainerFrame::ReflowDirtyChild(nsIPresShell* aPresShell,
                                       nsIFrame*     aChild)
{
  if (aPresShell && !(mState & NS_FRAME_HAS_DIRTY_CHILDREN)) {
    mState |= NS_FRAME_HAS_DIRTY_CHILDREN;
    aPresShell->AppendReflowCommand(this, eReflowType_ReflowDirty, nsnull);
  }
  return NS_OK;
}
