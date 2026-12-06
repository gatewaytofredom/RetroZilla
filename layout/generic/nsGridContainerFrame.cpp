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
#include "nsITextContent.h"
#include "nsLayoutAtoms.h"
#include "nsIContent.h"
#include "nsStyleContext.h"
#include "nsStyleConsts.h"
#include "nsCSSValue.h"
#include "nsCSSKeywords.h"
#include "nsIAtom.h"
#include "nsVoidArray.h"
#include "nsCRT.h"
#include "nsIPresShell.h"
#include "nsSpaceManager.h"

/* Per-child placement record used between the measuring pass and the
   positioning pass of Reflow(). */
struct RZGridItem {
  nsIFrame*            frame;
  nsHTMLReflowState*   reflowState;
  nsHTMLReflowMetrics* metrics;
  PRInt32              colStart, colSpan;
  PRInt32              rowStart, rowSpan;
};

/* Resolve a gap value (length or percent) to app units; anything else
   (normal/auto keywords) is zero. */
static nscoord
RZResolveGap(nsPresContext* aPresContext, const nsCSSValue& aValue,
             nscoord aAvailable, PRBool aAvailableDefinite)
{
  float scale = aPresContext->ScaledPixelsToTwips();
  if (eCSSUnit_Pixel == aValue.GetUnit()) {
    return NSFloatPixelsToTwips(aValue.GetFloatValue(), scale);
  }
  if (eCSSUnit_Percent == aValue.GetUnit() && aAvailableDefinite) {
    return (nscoord)((float)aAvailable * aValue.GetPercentValue());
  }
  /* other length units (em etc.) are not resolved here */
  if (aValue.IsLengthUnit()) {
    return aValue.GetLengthTwips();
  }
  return 0;
}

/* Resolve a grid-template track list (an eCSSUnit_Array of px/percent/fr/
   keyword items, as parsed by cards 030/032) into concrete track sizes in
   app units.  Returns a newly allocated array of aCount sizes plus parallel
   "auto" flags and fr weights (fr tracks are marked auto here and receive
   their final size from the caller after auto tracks are measured).
   Handles repeat(auto-fill|auto-fit, ...) markers produced by the parser.
   Returns nsnull when the property has no explicit track list. */
static nscoord*
RZResolveTracks(nsPresContext* aPresContext, const nsCSSValue& aValue,
                nscoord aAvailable, PRBool aAvailableDefinite, nscoord aGap,
                PRInt32& aCount, PRBool*& aIsAuto, float*& aFr)
{
  aCount = 0;
  aIsAuto = nsnull;
  aFr = nsnull;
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
  float scale = aPresContext->ScaledPixelsToTwips();

  /* First expand the raw item list into a working list, expanding
     repeat(auto-fill/auto-fit, ...) markers against the available size. */
  nsVoidArray work;
  PRUint32 i;
  for (i = 0; i < n; i++) {
    const nsCSSValue& v = arr->Item((PRUint16)i);
    if (eCSSUnit_String == v.GetUnit()) {
      nsAutoString s;
      v.GetStringValue(s);
      if (s.EqualsLiteral("rz-auto-fill") || s.EqualsLiteral("rz-auto-fit")) {
        /* the pattern is everything that follows the marker */
        PRInt32 patternCount = (PRInt32)(n - i - 1);
        if (patternCount < 1) {
          patternCount = 1;
        }
        /* pattern size: sum of fixed px items; percent/fr/auto count as 0 */
        nscoord patternSize = 0;
        PRInt32 p;
        for (p = 0; p < patternCount; p++) {
          const nsCSSValue& pv = arr->Item((PRUint16)(i + 1 + p));
          if (eCSSUnit_Pixel == pv.GetUnit()) {
            patternSize += NSFloatPixelsToTwips(pv.GetFloatValue(), scale);
          }
          else if (eCSSUnit_Percent == pv.GetUnit() && aAvailableDefinite) {
            patternSize += (nscoord)((float)aAvailable * pv.GetPercentValue());
          }
        }
        PRInt32 reps = 1;
        if (aAvailableDefinite && patternSize > 0) {
          nscoord unit = patternSize + aGap;
          if (unit > 0) {
            reps = (PRInt32)((aAvailable + aGap) / unit);
            if (reps < 1) reps = 1;
          }
        }
        PRInt32 r;
        for (r = 0; r < reps; r++) {
          for (p = 0; p < patternCount; p++) {
            work.AppendElement(new nsCSSValue(arr->Item((PRUint16)(i + 1 + p))));
          }
        }
        i += patternCount; /* skip the pattern; loop increment moves past it */
        continue;
      }
    }
    work.AppendElement(new nsCSSValue(v));
  }

  PRInt32 count = work.Count();
  if (0 == count) {
    return nsnull;
  }
  nscoord* sizes = new nscoord[count];
  PRBool* autos = new PRBool[count];
  float* frs = new float[count];
  if (!sizes || !autos || !frs) {
    delete[] sizes;
    delete[] autos;
    delete[] frs;
    PRInt32 j;
    for (j = 0; j < count; j++) {
      delete NS_STATIC_CAST(nsCSSValue*, work.ElementAt(j));
    }
    return nsnull;
  }
  for (i = 0; i < (PRUint32)count; i++) {
    const nsCSSValue& v = *NS_STATIC_CAST(nsCSSValue*, work.ElementAt(i));
    if (eCSSUnit_Pixel == v.GetUnit()) {
      sizes[i] = NSFloatPixelsToTwips(v.GetFloatValue(), scale);
      autos[i] = PR_FALSE;
      frs[i] = 0.0f;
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
      frs[i] = 0.0f;
    }
    else if (eCSSUnit_Proportional == v.GetUnit()) {
      /* fr track: final size assigned by the caller after auto measurement */
      sizes[i] = 0;
      autos[i] = PR_TRUE;
      frs[i] = v.GetFloatValue();
      if (frs[i] < 0.0f) frs[i] = 0.0f;
    }
    else {
      /* auto / min-content / max-content and other keywords */
      sizes[i] = 0;
      autos[i] = PR_TRUE;
      frs[i] = 0.0f;
    }
  }
  PRInt32 j;
  for (j = 0; j < count; j++) {
    delete NS_STATIC_CAST(nsCSSValue*, work.ElementAt(j));
  }
  aCount = count;
  aIsAuto = autos;
  aFr = frs;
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
  RemoveStateBits(NS_FRAME_HAS_DIRTY_CHILDREN);

  nsAutoSpaceManager autoSpaceManager(
    NS_CONST_CAST(nsHTMLReflowState&, aReflowState));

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

  /* RetroZilla (card 032): row-gap / column-gap / grid-gap / gap */
  nscoord colGap = RZResolveGap(aPresContext, pos->mColumnGap, availW, widthDefinite);
  nscoord rowGap = RZResolveGap(aPresContext, pos->mRowGap, availH, heightDefinite);
  if (0 == colGap && 0 == rowGap) {
    const nsCSSValue& gapVal = (pos->mGap.GetUnit() != eCSSUnit_Null)
                                 ? pos->mGap : pos->mGridGap;
    if (eCSSUnit_Array == gapVal.GetUnit()) {
      /* shorthand stored as a 1-2 item array: row then column */
      nsCSSValue::Array* g = gapVal.GetArrayValue();
      if (g && g->Count() >= 1) {
        rowGap = RZResolveGap(aPresContext, g->Item(0), availH, heightDefinite);
        colGap = g->Count() >= 2 ? RZResolveGap(aPresContext, g->Item(1), availW, widthDefinite)
                                 : rowGap;
      }
    } else if (eCSSUnit_Null != gapVal.GetUnit()) {
      rowGap = RZResolveGap(aPresContext, gapVal, availH, heightDefinite);
      colGap = RZResolveGap(aPresContext, gapVal, availW, widthDefinite);
    }
  }

  PRInt32 colCount = 0, rowCount = 0;
  PRBool* colAuto = nsnull;
  PRBool* rowAuto = nsnull;
  float* colFr = nsnull;
  float* rowFr = nsnull;
  nscoord* colW = RZResolveTracks(aPresContext, pos->mGridTemplateColumns,
                                  availW, widthDefinite, colGap,
                                  colCount, colAuto, colFr);
  nscoord* rowH = RZResolveTracks(aPresContext, pos->mGridTemplateRows,
                                  availH, heightDefinite, rowGap,
                                  rowCount, rowAuto, rowFr);
  if (colCount < 1) {
    colCount = 1;
    colW = new nscoord[1];
    colAuto = new PRBool[1];
    colFr = new float[1];
    colW[0] = widthDefinite ? availW : 0;
    colAuto[0] = !widthDefinite;
    colFr[0] = 0.0f;
  }
  if (rowCount < 1) {
    rowCount = 1;
    rowH = new nscoord[1];
    rowAuto = new PRBool[1];
    rowFr = new float[1];
    rowH[0] = 0;
    rowAuto[0] = PR_TRUE;
    rowFr[0] = 0.0f;
  }

  nscoord bpLeft = aReflowState.mComputedBorderPadding.left;
  nscoord bpTop  = aReflowState.mComputedBorderPadding.top;

  /* Pass 1: reflow every child at the origin with the span-constrained size
     to measure the auto tracks. */
  nsVoidArray items;
  PRInt32 cursorCol = 0, cursorRow = 0;
  nsIFrame* child;
  for (child = GetFirstChild(nsnull); child; child = child->GetNextSibling()) {
    if (child->GetType() == nsLayoutAtoms::textFrame) {
      nsCOMPtr<nsITextContent> textContent(do_QueryInterface(child->GetContent()));
      if (textContent && textContent->IsOnlyWhitespace()) {
        continue;
      }
    }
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
    if (it->rowStart + it->rowSpan > rowCount) {
      PRInt32 newRows = it->rowStart + it->rowSpan;
      nscoord* newH = new nscoord[newRows];
      PRBool* newAuto = new PRBool[newRows];
      float* newFr = new float[newRows];
      if (newH && newAuto && newFr) {
        PRInt32 r;
        for (r = 0; r < rowCount; r++) {
          newH[r] = rowH[r];
          newAuto[r] = rowAuto[r];
          newFr[r] = rowFr[r];
        }
        for (; r < newRows; r++) {
          newH[r] = 0;
          newAuto[r] = PR_TRUE;
          newFr[r] = 0.0f;
        }
        delete[] rowH;
        delete[] rowAuto;
        delete[] rowFr;
        rowH = newH;
        rowAuto = newAuto;
        rowFr = newFr;
        rowCount = newRows;
      } else {
        delete[] newH;
        delete[] newAuto;
        delete[] newFr;
      }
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
    if (!wAuto) {
      nscoord cw = w - childRS->mComputedBorderPadding.LeftRight();
      if (cw < 0) cw = 0;
      childRS->mComputedWidth = cw;
    }
    if (!hAuto) {
      nscoord ch = h - childRS->mComputedBorderPadding.TopBottom();
      if (ch < 0) ch = 0;
      childRS->mComputedHeight = ch;
    }
    it->reflowState = childRS;
    it->metrics = childMetrics;
    if (child->GetStateBits() & NS_FRAME_FIRST_REFLOW) {
      child->AddStateBits(NS_FRAME_IS_DIRTY);
      childRS->reason = eReflowReason_Initial;
    }
    nsReflowStatus childStatus = NS_FRAME_COMPLETE;
    ReflowChild(child, aPresContext, *childMetrics, *childRS, 0, 0, 0, childStatus);
    FinishReflowChild(child, aPresContext, childRS, *childMetrics, 0, 0, NS_FRAME_NO_MOVE_FRAME);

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

  /* RetroZilla (card 032): distribute the remaining space among fr tracks
     (only along a definite axis; otherwise fr tracks stay content-sized). */
  PRInt32 k;
  if (widthDefinite && colFr) {
    nscoord used = colGap * (colCount - 1);
    float totalFr = 0.0f;
    for (k = 0; k < colCount; k++) {
      if (colFr[k] > 0.0f) totalFr += colFr[k];
      else used += colW[k];
    }
    if (totalFr > 0.0f) {
      nscoord remaining = availW - used;
      if (remaining < 0) remaining = 0;
      for (k = 0; k < colCount; k++) {
        if (colFr[k] > 0.0f) {
          colW[k] = (nscoord)((float)remaining * colFr[k] / totalFr);
          colAuto[k] = PR_FALSE;
        }
      }
    }
  }
  if (heightDefinite && rowFr) {
    nscoord used = rowGap * (rowCount - 1);
    float totalFr = 0.0f;
    for (k = 0; k < rowCount; k++) {
      if (rowFr[k] > 0.0f) totalFr += rowFr[k];
      else used += rowH[k];
    }
    if (totalFr > 0.0f) {
      nscoord remaining = availH - used;
      if (remaining < 0) remaining = 0;
      for (k = 0; k < rowCount; k++) {
        if (rowFr[k] > 0.0f) {
          rowH[k] = (nscoord)((float)remaining * rowFr[k] / totalFr);
          rowAuto[k] = PR_FALSE;
        }
      }
    }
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
    if (it->colSpan > 1 && !wAuto) {
      w += (it->colSpan - 1) * colGap;
    }
    if (it->rowSpan > 1 && !hAuto) {
      h += (it->rowSpan - 1) * rowGap;
    }
    nscoord x = bpLeft + it->colStart * colGap, y = bpTop + it->rowStart * rowGap;
    for (k = 0; k < it->colStart; k++) x += colW[k];
    for (k = 0; k < it->rowStart; k++) y += rowH[k];

    nsSize availFinal(wAuto ? availW : w, hAuto ? NS_UNCONSTRAINEDSIZE : h);
    nsHTMLReflowState rsFinal(aPresContext, aReflowState, it->frame, availFinal);
    rsFinal.reason = eReflowReason_Resize;
    if (!wAuto) {
      nscoord cw = w - rsFinal.mComputedBorderPadding.LeftRight();
      if (cw < 0) cw = 0;
      rsFinal.mComputedWidth = cw;
      rsFinal.availableWidth = w;
    }
    if (!hAuto) {
      nscoord ch = h - rsFinal.mComputedBorderPadding.TopBottom();
      if (ch < 0) ch = 0;
      rsFinal.mComputedHeight = ch;
      rsFinal.availableHeight = h;
    }
    it->frame->AddStateBits(NS_FRAME_IS_DIRTY);
    nsReflowStatus childStatus = NS_FRAME_COMPLETE;
    ReflowChild(it->frame, aPresContext, *it->metrics, rsFinal, x, y,
                0, childStatus);
    FinishReflowChild(it->frame, aPresContext, &rsFinal, *it->metrics,
                      x, y, 0);
  }

  /* Container size: definite axis uses the available size, otherwise the
     sum of the track sizes. */
  nscoord contentW = colGap * (colCount - 1), contentH = rowGap * (rowCount - 1);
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
    nsRect childOverflow = it->metrics->mOverflowArea + it->frame->GetPosition();
    aDesiredSize.mOverflowArea.UnionRect(aDesiredSize.mOverflowArea, childOverflow);
    delete it->reflowState;
    delete it->metrics;
    delete it;
  }
  delete[] colW;
  delete[] rowH;
  delete[] colAuto;
  delete[] rowAuto;
  delete[] colFr;
  delete[] rowFr;
  return NS_OK;
}

NS_IMETHODIMP
nsGridContainerFrame::ReflowDirtyChild(nsIPresShell* aPresShell,
                                       nsIFrame*     aChild)
{
  AddStateBits(NS_FRAME_IS_DIRTY);
  if (aPresShell && !(GetStateBits() & NS_FRAME_HAS_DIRTY_CHILDREN)) {
    AddStateBits(NS_FRAME_HAS_DIRTY_CHILDREN);
    if (mParent) {
      return mParent->ReflowDirtyChild(aPresShell, this);
    }
    aPresShell->AppendReflowCommand(this, eReflowType_ReflowDirty, nsnull);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsGridContainerFrame::AppendFrames(nsIAtom*  aListName,
                                   nsIFrame* aFrameList)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aFrameList) {
    mFrames.AppendFrames(this, aFrameList);
    nsPresContext* pc = GetPresContext();
    if (pc) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsGridContainerFrame::InsertFrames(nsIAtom*  aListName,
                                   nsIFrame* aPrevFrame,
                                   nsIFrame* aFrameList)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aFrameList) {
    mFrames.InsertFrames(this, aPrevFrame, aFrameList);
    nsPresContext* pc = GetPresContext();
    if (pc) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsGridContainerFrame::RemoveFrame(nsIAtom*  aListName,
                                  nsIFrame* aOldFrame)
{
  if (aListName) {
    return NS_ERROR_INVALID_ARG;
  }
  if (aOldFrame) {
    mFrames.DestroyFrame(GetPresContext(), aOldFrame);
    nsPresContext* pc = GetPresContext();
    if (pc) {
      ReflowDirtyChild(pc->PresShell(), nsnull);
    }
  }
  return NS_OK;
}
