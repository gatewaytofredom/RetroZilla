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

/* RetroZilla (card 031): basic CSS Grid container frame. */

#include "nsGridContainerFrame.h"
#include "nsPresContext.h"
#include "nsHTMLReflowState.h"
#include "nsHTMLReflowMetrics.h"
#include "nsIContent.h"
#include "nsStyleContext.h"
#include "nsStyleConsts.h"
#include "nsCSSValue.h"
#include "nsCSSKeywords.h"
#include "nsIAtom.h"
#include "nsVoidArray.h"
#include "nsCRT.h"

/* Per-child placement record used between the measuring pass and the
   positioning pass of Reflow(). */
struct RZGridItem {
  nsIFrame*            frame;
  nsHTMLReflowState*   reflowState;
  nsHTMLReflowMetrics* metrics;
  PRInt32              colStart, colSpan;
  PRInt32              rowStart, rowSpan;
};

/* Resolve a grid-template track list (an eCSSUnit_Array of px/percent/fr/
   keyword items, as parsed by card 030) into concrete track sizes in app
   units.  Returns a newly allocated array of aCount sizes and a parallel
   array of "auto" flags (fr/auto/keywords and percent-with-indefinite-
   available are auto for now; fr is card 032).  Returns nsnull when the
   property has no explicit track list. */
static nscoord*
RZResolveTracks(nsPresContext* aPresContext, const nsCSSValue& aValue,
                nscoord aAvailable, PRBool aAvailableDefinite,
                PRInt32& aCount, PRBool*& aIsAuto)
{
  aCount = 0;
  aIsAuto = nsnull;
  if (aValue.GetUnit() != eCSSUnit_Array) {
    return nsnull;
  }
  nsCSSValue::Array* arr = aValue.GetArrayValue();
  if (!arr) {
    return nsnull;
  }
  PRUint32 n = arr->Count();
  if (0 == n) {
    return nsnull;
  }
  nscoord* sizes = new nscoord[n];
  PRBool* autos = new PRBool[n];
  if (!sizes || !autos) {
    delete[] sizes;
    delete[] autos;
    return nsnull;
  }
  float scale = aPresContext->ScaledPixelsToTwips();
  PRUint32 i;
  for (i = 0; i < n; i++) {
    const nsCSSValue& v = arr->Item((PRUint16)i);
    if (eCSSUnit_Pixel == v.GetUnit()) {
      sizes[i] = NSFloatPixelsToTwips(v.GetFloatValue(), scale);
      autos[i] = PR_FALSE;
    }
    else if (eCSSUnit_Percent == v.GetUnit()) {
      if (aAvailableDefinite) {
        /* GetPercentValue() returns the fraction (e.g. 0.5 for 50%) */
        sizes[i] = (nscoord)((float)aAvailable * v.GetPercentValue());
        autos[i] = PR_FALSE;
      }
      else {
        sizes[i] = 0;
        autos[i] = PR_TRUE;
      }
    }
    else {
      /* fr (eCSSUnit_Proportional), auto and other keywords: auto for now */
      sizes[i] = 0;
      autos[i] = PR_TRUE;
    }
  }
  aCount = (PRInt32)n;
  aIsAuto = autos;
  return sizes;
}

/* Parse a grid-column / grid-row value (an eCSSUnit_Array of integer line
   numbers, the NS_GRID_LINE_SEP '/' separator, and 'span N', as parsed by
   card 030) into a 0-based start index and span.  Line numbers are 1-based;
   negative numbers count from the end.  aIsAuto is PR_TRUE when no start
   line was given (auto-placement). */
static void
RZParsePlacement(const nsCSSValue& aValue, PRInt32 aTrackCount,
                 PRInt32& aStart, PRInt32& aSpan, PRBool& aIsAuto)
{
  aStart = 0;
  aSpan = 1;
  aIsAuto = PR_TRUE;
  if (aTrackCount < 1) {
    aTrackCount = 1;
  }
  if (aValue.GetUnit() != eCSSUnit_Array) {
    return;
  }
  nsCSSValue::Array* arr = aValue.GetArrayValue();
  if (!arr) {
    return;
  }
  PRUint32 n = arr->Count();
  PRInt32 startLine = 0, endLine = 0, spanN = 1;
  PRBool haveStart = PR_FALSE, haveSep = PR_FALSE;
  PRBool haveEnd = PR_FALSE, haveSpan = PR_FALSE;
  PRUint32 i;
  for (i = 0; i < n; i++) {
    const nsCSSValue& v = arr->Item((PRUint16)i);
    if (eCSSUnit_Integer == v.GetUnit()) {
      PRInt32 line = v.GetIntValue();
      if (!haveStart) {
        startLine = line;
        haveStart = PR_TRUE;
      }
      else if (haveSep && !haveEnd) {
        endLine = line;
        haveEnd = PR_TRUE;
      }
      else if (haveSpan) {
        spanN = line;
      }
    }
    else if (eCSSUnit_Enumerated == v.GetUnit()) {
      if (NS_GRID_LINE_SEP == v.GetIntValue()) {
        haveSep = PR_TRUE;
      }
      else if (eCSSKeyword_span == v.GetIntValue()) {
        haveSpan = PR_TRUE;
      }
    }
  }
  if (haveSpan) {
    aSpan = spanN;
  }
  if (haveStart) {
    aIsAuto = PR_FALSE;
    PRInt32 s = startLine > 0 ? startLine - 1 : aTrackCount + startLine + 1;
    if (s < 0) s = 0;
    if (s >= aTrackCount) s = aTrackCount - 1;
    aStart = s;
    if (haveEnd && !haveSpan) {
      PRInt32 e = endLine > 0 ? endLine - 1 : aTrackCount + endLine + 1;
      PRInt32 span = e - s;
      if (span < 1) span = 1;
      aSpan = span;
    }
  }
  if (aStart + aSpan > aTrackCount) {
    aSpan = aTrackCount - aStart;
  }
  if (aSpan < 1) {
    aSpan = 1;
  }
}

nsresult
NS_NewGridContainerFrame(nsIPresShell* aPresShell, nsIFrame** aNewFrame)
{
  NS_PRECONDITION(aNewFrame, "null OUT ptr");
  if (nsnull == aNewFrame) {
    return NS_ERROR_NULL_POINTER;
  }
  nsGridContainerFrame* it = new (aPresShell) nsGridContainerFrame;
  if (nsnull == it) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  *aNewFrame = it;
  return NS_OK;
}

nsGridContainerFrame::nsGridContainerFrame()
{
}

nsGridContainerFrame::~nsGridContainerFrame()
{
}

nsIAtom*
nsGridContainerFrame::GetType() const
{
  static nsIAtom* sGridContainerFrameAtom = nsnull;
  if (!sGridContainerFrameAtom) {
    sGridContainerFrameAtom = do_GetAtom("gridContainerFrame").get();
  }
  return sGridContainerFrameAtom;
}

#ifdef DEBUG
NS_IMETHODIMP
nsGridContainerFrame::GetFrameName(nsString& aResult) const
{
  return NS_ERROR_NOT_IMPLEMENTED;
}
#endif

NS_IMETHODIMP
nsGridContainerFrame::Reflow(nsPresContext*          aPresContext,
                             nsHTMLReflowMetrics&     aDesiredSize,
                             const nsHTMLReflowState& aReflowState,
                             nsReflowStatus&          aStatus)
{
  aStatus = NS_FRAME_COMPLETE;

  const nsStylePosition* pos = GetStylePosition();

  nscoord availW = aReflowState.mComputedWidth;
  PRBool widthDefinite = (availW != NS_UNCONSTRAINEDSIZE);
  if (!widthDefinite) {
    availW = aReflowState.availableWidth;
    if (availW == NS_UNCONSTRAINEDSIZE) {
      availW = 0;
    }
  }
  nscoord availH = aReflowState.mComputedHeight;
  PRBool heightDefinite = (availH != NS_UNCONSTRAINEDSIZE);

  PRInt32 colCount = 0, rowCount = 0;
  PRBool* colAuto = nsnull;
  PRBool* rowAuto = nsnull;
  nscoord* colW = RZResolveTracks(aPresContext, pos->mGridTemplateColumns,
                                  availW, widthDefinite, colCount, colAuto);
  nscoord* rowH = RZResolveTracks(aPresContext, pos->mGridTemplateRows,
                                  availH, heightDefinite, rowCount, rowAuto);
  if (colCount < 1) {
    colCount = 1;
    colW = new nscoord[1];
    colAuto = new PRBool[1];
    colW[0] = widthDefinite ? availW : 0;
    colAuto[0] = !widthDefinite;
  }
  if (rowCount < 1) {
    rowCount = 1;
    rowH = new nscoord[1];
    rowAuto = new PRBool[1];
    rowH[0] = 0;
    rowAuto[0] = PR_TRUE;
  }

  nscoord bpLeft = aReflowState.mComputedBorderPadding.left;
  nscoord bpTop  = aReflowState.mComputedBorderPadding.top;

  /* Pass 1: reflow every child at the origin with the span-constrained size
     to measure the auto tracks. */
  nsVoidArray items;
  PRInt32 cursorCol = 0, cursorRow = 0;
  nsIFrame* child;
  for (child = GetFirstChild(nsnull); child; child = child->GetNextSibling()) {
    const nsStylePosition* cpos = child->GetStyleContext()->GetStylePosition();
    RZGridItem* it = new RZGridItem;
    if (!it) {
      continue;
    }
    it->frame = child;
    PRBool colAutoItem, rowAutoItem;
    RZParsePlacement(cpos->mGridColumn, colCount,
                     it->colStart, it->colSpan, colAutoItem);
    RZParsePlacement(cpos->mGridRow, rowCount,
                     it->rowStart, it->rowSpan, rowAutoItem);
    if (colAutoItem) {
      it->colStart = cursorCol;
    }
    if (rowAutoItem) {
      it->rowStart = cursorRow;
    }
    /* advance the auto-placement cursor (row-major flow) */
    cursorCol += it->colSpan;
    if (cursorCol >= colCount) {
      cursorCol = 0;
      cursorRow += it->rowSpan;
    }

    nscoord w = 0, h = 0;
    PRBool wAuto = PR_FALSE, hAuto = PR_FALSE;
    PRInt32 k;
    for (k = 0; k < it->colSpan; k++) {
      PRInt32 c = it->colStart + k;
      if (c >= colCount) break;
      if (colAuto[c]) wAuto = PR_TRUE; else w += colW[c];
    }
    for (k = 0; k < it->rowSpan; k++) {
      PRInt32 r = it->rowStart + k;
      if (r >= rowCount) break;
      if (rowAuto[r]) hAuto = PR_TRUE; else h += rowH[r];
    }

    nscoord availForW = wAuto ? availW : w;
    nscoord availForH = hAuto ? NS_UNCONSTRAINEDSIZE : h;
    nsHTMLReflowState* childRS =
      new nsHTMLReflowState(aPresContext, aReflowState, child,
                            nsSize(availForW, availForH));
    nsHTMLReflowMetrics* childMetrics = new nsHTMLReflowMetrics(PR_FALSE);
    if (!childRS || !childMetrics) {
      delete childRS;
      delete childMetrics;
      delete it;
      continue;
    }
    childRS->mComputedWidth = wAuto ? NS_UNCONSTRAINEDSIZE : w;
    childRS->mComputedHeight = hAuto ? NS_UNCONSTRAINEDSIZE : h;
    it->reflowState = childRS;
    it->metrics = childMetrics;
    nsReflowStatus childStatus = NS_FRAME_COMPLETE;
    ReflowChild(child, aPresContext, *childMetrics, *childRS, 0, 0, 0, childStatus);

    /* grow auto tracks to fit the measured child */
    for (k = 0; k < it->colSpan; k++) {
      PRInt32 c = it->colStart + k;
      if (c >= colCount) break;
      if (colAuto[c] && childMetrics->width > colW[c]) colW[c] = childMetrics->width;
    }
    for (k = 0; k < it->rowSpan; k++) {
      PRInt32 r = it->rowStart + k;
      if (r >= rowCount) break;
      if (rowAuto[r] && childMetrics->height > rowH[r]) rowH[r] = childMetrics->height;
    }
    items.AppendElement(it);
  }

  /* Pass 2: position every child at its final grid cell. */
  PRInt32 i, nItems = items.Count();
  for (i = 0; i < nItems; i++) {
    RZGridItem* it = NS_STATIC_CAST(RZGridItem*, items.ElementAt(i));
    nscoord w = 0, h = 0;
    PRBool wAuto = PR_FALSE, hAuto = PR_FALSE;
    PRInt32 k;
    for (k = 0; k < it->colSpan; k++) {
      PRInt32 c = it->colStart + k;
      if (c >= colCount) break;
      if (colAuto[c]) wAuto = PR_TRUE; else w += colW[c];
    }
    for (k = 0; k < it->rowSpan; k++) {
      PRInt32 r = it->rowStart + k;
      if (r >= rowCount) break;
      if (rowAuto[r]) hAuto = PR_TRUE; else h += rowH[r];
    }
    nscoord x = bpLeft, y = bpTop;
    for (k = 0; k < it->colStart; k++) x += colW[k];
    for (k = 0; k < it->rowStart; k++) y += rowH[k];

    if (!wAuto) it->reflowState->mComputedWidth = w;
    if (!hAuto) it->reflowState->mComputedHeight = h;
    nsReflowStatus childStatus = NS_FRAME_COMPLETE;
    ReflowChild(it->frame, aPresContext, *it->metrics, *it->reflowState, x, y,
                0, childStatus);
    FinishReflowChild(it->frame, aPresContext, it->reflowState, *it->metrics,
                      x, y, 0);
  }

  /* Container size: definite axis uses the available size, otherwise the
     sum of the track sizes. */
  nscoord contentW = 0, contentH = 0;
  PRInt32 k;
  for (k = 0; k < colCount; k++) contentW += colW[k];
  for (k = 0; k < rowCount; k++) contentH += rowH[k];
  aDesiredSize.width =
    (widthDefinite ? availW : contentW) + aReflowState.mComputedBorderPadding.LeftRight();
  aDesiredSize.height =
    (heightDefinite ? availH : contentH) + aReflowState.mComputedBorderPadding.TopBottom();
  aDesiredSize.ascent = aDesiredSize.height;
  aDesiredSize.descent = 0;
  aDesiredSize.mOverflowArea.SetRect(0, 0, aDesiredSize.width, aDesiredSize.height);

  for (i = 0; i < nItems; i++) {
    RZGridItem* it = NS_STATIC_CAST(RZGridItem*, items.ElementAt(i));
    delete it->reflowState;
    delete it->metrics;
    delete it;
  }
  delete[] colW;
  delete[] rowH;
  delete[] colAuto;
  delete[] rowAuto;
  return NS_OK;
}
