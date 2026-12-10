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

/* RetroZilla (card 195): Opt-in frame-keyed intrinsic size side-table,
   aspect-ratio transfer helper, and logical child iterator. */

#ifndef nsRZIntrinsicSize_h___
#define nsRZIntrinsicSize_h___

#include "nscore.h"
#include "nsCoord.h"
#include "nsPoint.h"
#include "nsVoidArray.h"

class nsIFrame;
class nsPresContext;
class nsHTMLReflowState;
class nsHTMLReflowMetrics;
class nsFlexContainerFrame;
class nsStyleCoord;
class nsCSSValue;

struct RZIntrinsicSizes
{
  nscoord  minISize;
  nscoord  prefISize;
  nscoord  aspectRatioNum;
  nscoord  aspectRatioDen;
  PRUint32 generation;
};

/*
 * Iterates logical in-flow child frames of a Flex or Grid container.
 * Skips whitespace-only text frames, optionally skips placeholder frames
 * (positioning them at aPlaceholderPos), and flattens any residual
 * display:contents subtrees (Card 168).
 */
class RZLogicalChildIterator
{
public:
  RZLogicalChildIterator(nsIFrame* aContainer,
                         PRBool aSkipPlaceholders,
                         const nsPoint& aPlaceholderPos);
  nsIFrame* Next();

private:
  nsAutoVoidArray mStack;
  PRBool          mSkipPlaceholders;
  nsPoint         mPlaceholderPos;
};

RZIntrinsicSizes RZ_GetIntrinsicISizes(nsPresContext*           aPresContext,
                                       nsIFrame*                aFrame,
                                       const nsHTMLReflowState& aParentReflowState,
                                       PRBool                   aForceRefresh = PR_FALSE);

PRBool RZ_IsIntrinsicSizeCoord(const nsStyleCoord& aCoord);

PRBool RZ_IsProbingIntrinsicISizes(nsIFrame* aFrame);

nscoord RZ_ResolveIntrinsicSize(nsPresContext*           aPresContext,
                                nsIFrame*                aFrame,
                                const nsHTMLReflowState& aParentReflowState,
                                const nsStyleCoord&      aCoord,
                                nscoord                  aAvailBorderBox,
                                nscoord                  aChildBP,
                                const RZIntrinsicSizes*  aPrecomputedSizes = nsnull);

void RZ_StoreIntrinsicISizes(nsPresContext*          aPresContext,
                             nsIFrame*               aFrame,
                             const RZIntrinsicSizes& aSizes);

void RZ_RemoveIntrinsicISizes(nsPresContext* aPresContext,
                              nsIFrame*      aFrame);

void RZ_InvalidateIntrinsicISizes(nsPresContext* aPresContext,
                                  nsIFrame*      aFrame);

PRBool RZ_ExtractAspectRatio(nsIFrame* aFrame,
                             nscoord&  aRatioNum,
                             nscoord&  aRatioDen);

void RZ_ApplyAspectRatio(nscoord  aRatioNum,
                         nscoord  aRatioDen,
                         nscoord  aMinBlock,
                         nscoord  aMaxBlock,
                         nscoord& aMinInline,
                         nscoord& aMaxInline);

/* -------------------------------------------------------------------------
 * Flex line layout & alignment helpers (implemented in nsFlexLineLayout.cpp)
 * ------------------------------------------------------------------------- */

struct RZFlexItem
{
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
  nscoord              baseline;
  PRBool               isBaselineAligned;
  nscoord              minCrossContent;
  nscoord              maxCrossContent;
  PRBool               hasFitContentCross;
};

struct RZFlexLine
{
  PRInt32 startIdx;
  PRInt32 count;
  nscoord crossSize;
  nscoord crossPos;
  nscoord maxBaseline;
};

nscoord RZFlexResolveGap(nsPresContext* aPresContext,
                         const nsCSSValue& aValue,
                         nscoord aAvailable,
                         PRBool aAvailableDefinite);

nscoord RZResolveFlexMargin(const nsStyleCoord& aCoord,
                            nscoord aWidthAvail,
                            PRBool aWidthDefinite,
                            PRBool& aIsAuto);

nscoord RZResolveFlexCoord(const nsStyleCoord& aCoord,
                           nscoord aAvailable,
                           PRBool aAvailableDefinite,
                           nscoord aFallback);

nscoord RZClampFlexCrossSize(const RZFlexItem* aItem,
                             nscoord aCrossSize,
                             PRBool aIsRow,
                             nscoord aCrossAvail,
                             PRBool aCrossDefinite);

void RZApplyBlockifiedInlineSize(nsIFrame* aChild,
                                 nsHTMLReflowState& aRS,
                                 nscoord aAvailW,
                                 PRBool aWidthDefinite,
                                 nscoord aAvailH,
                                 PRBool aHeightDefinite,
                                 PRBool aSkipWidth);

void RZSortFlexItemsByOrder(nsVoidArray& aItems);

void RZPartitionFlexLines(nsVoidArray& aItems,
                          nsVoidArray& aLines,
                          PRBool aIsWrap,
                          PRBool aMainDefinite,
                          nscoord aMainAvail,
                          nscoord aMainGap);

void RZResolveFlexLines(nsFlexContainerFrame* aContainer,
                        nsPresContext* aPresContext,
                        const nsHTMLReflowState& aReflowState,
                        nsVoidArray& aItems,
                        nsVoidArray& aLines,
                        PRBool aIsRow,
                        PRBool aMainDefinite,
                        nscoord aMainAvail,
                        nscoord aMainGap,
                        PRBool aWidthDefinite,
                        nscoord aAvailW,
                        PRBool aHeightDefinite,
                        nscoord aAvailH);

void RZAlignFlexLinesAndItems(nsFlexContainerFrame* aContainer,
                              nsPresContext* aPresContext,
                              const nsHTMLReflowState& aReflowState,
                              nsVoidArray& aItems,
                              nsVoidArray& aLines,
                              PRBool aIsRow,
                              PRBool aIsReverse,
                              PRBool aIsWrap,
                              PRBool aIsWrapReverse,
                              PRBool aMainDefinite,
                              nscoord aMainAvail,
                              nscoord aMainGap,
                              PRBool aCrossDefinite,
                              nscoord aCrossAvail,
                              nscoord aCrossGap,
                              PRBool aWidthDefinite,
                              nscoord aAvailW,
                              PRBool aHeightDefinite,
                              nscoord aAvailH,
                              nscoord aBpLeft,
                              nscoord aBpTop,
                              nscoord& aMaxLineMain,
                              nscoord& aTotalLineCross);

#endif /* nsRZIntrinsicSize_h___ */
