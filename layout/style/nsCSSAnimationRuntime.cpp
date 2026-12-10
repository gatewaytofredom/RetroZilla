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
 * either of the GNU General Public License Version 2 or later (the "GPL"),
 * or the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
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

#include "nsCSSAnimationRuntime.h"
#include "nsRuleNode.h"
#include "nsCSSStruct.h"
#include "nsStyleStruct.h"
#include "nsStyleContext.h"
#include "nsCSSKeywords.h"
#include "nsStyleConsts.h"
#include "nsPresContext.h"
#include "nsIContent.h"
#include "nsIDocument.h"
#include "nsIDOMDocumentEvent.h"
#include "nsIDOMEvent.h"
#include "nsIDOMEventTarget.h"
#include "nsContentUtils.h"
#include "nsComponentManagerUtils.h"

NS_IMPL_ISUPPORTS1(nsRZAnimTimerCallback, nsITimerCallback)

NS_IMETHODIMP
nsRZAnimTimerCallback::Notify(nsITimer* aTimer)
{
  if (mManager) {
    mManager->OnTimerFired(mEntryId);
  }
  return NS_OK;
}

// ---------------------------------------------------------------------------
// nsRuleNode::RZComputeAnimData
// ---------------------------------------------------------------------------

static PRBool
RZIsTimingFnArray(nsCSSValue::Array* aArr)
{
  if (!aArr || aArr->Count() < 2 || eCSSUnit_String != aArr->Item(0).GetUnit()) {
    return PR_FALSE;
  }
  nsAutoString fn;
  aArr->Item(0).GetStringValue(fn);
  return fn.LowerCaseEqualsLiteral("cubic-bezier") ||
         fn.LowerCaseEqualsLiteral("steps");
}

static PRUint32
RZGetListCount(const nsCSSValue& aVal)
{
  if (eCSSUnit_Null == aVal.GetUnit()) {
    return 0;
  }
  if (eCSSUnit_Array == aVal.GetUnit()) {
    nsCSSValue::Array* arr = aVal.GetArrayValue();
    if (arr && arr->Count() > 0 && !RZIsTimingFnArray(arr)) {
      return arr->Count();
    }
  }
  return 1;
}

static const nsCSSValue&
RZGetListItem(const nsCSSValue& aVal, PRUint32 aIndex)
{
  if (eCSSUnit_Array == aVal.GetUnit()) {
    nsCSSValue::Array* arr = aVal.GetArrayValue();
    if (arr && arr->Count() > 0 && !RZIsTimingFnArray(arr)) {
      return arr->Item(PRUint16(aIndex % arr->Count()));
    }
  }
  return aVal;
}

static PRInt32
RZTimeToMs(const nsCSSValue& aVal)
{
  nsCSSUnit unit = aVal.GetUnit();
  if (eCSSUnit_Seconds == unit) {
    return PRInt32(aVal.GetFloatValue() * 1000.0f);
  }
  if (eCSSUnit_Milliseconds == unit) {
    return PRInt32(aVal.GetFloatValue());
  }
  return 0;
}

void
nsRuleNode::RZComputeAnimData(const nsCSSDisplay& aDisplayData,
                              nsStyleDisplay* aDisplay,
                              const nsStyleDisplay* aParentDisplay,
                              nsStyleContext* aContext,
                              PRBool& aCanStoreInRuleTree)
{
  PRBool hasTrans =
    (eCSSUnit_Null != aDisplayData.mTransitionProperty.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mTransitionDuration.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mTransitionDelay.GetUnit());
  PRBool hasAnim =
    (eCSSUnit_Null != aDisplayData.mAnimationName.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mAnimationDuration.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mAnimationDelay.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mAnimationIterationCount.GetUnit() ||
     eCSSUnit_Null != aDisplayData.mAnimationPlayState.GetUnit());

  if (!hasTrans && !hasAnim) {
    return;
  }

  nsRZAnimData* data = new nsRZAnimData();
  if (!data) {
    return;
  }
  data->AddRef();

  if (hasTrans) {
    PRUint32 count = RZGetListCount(aDisplayData.mTransitionProperty);
    if (count == 0) {
      count = 1;
    }
    PRUint32 i;
    for (i = 0; i < count; i++) {
      nsRZTransitionSpec spec;
      spec.mProperty.AssignLiteral("all");
      spec.mDurationMs = 0;
      spec.mDelayMs = 0;

      if (eCSSUnit_Null != aDisplayData.mTransitionProperty.GetUnit()) {
        const nsCSSValue& pv = RZGetListItem(aDisplayData.mTransitionProperty, i);
        if (eCSSUnit_None == pv.GetUnit()) {
          spec.mProperty.AssignLiteral("none");
        } else if (eCSSUnit_Enumerated == pv.GetUnit() &&
                   eCSSKeyword_all == pv.GetIntValue()) {
          spec.mProperty.AssignLiteral("all");
        } else if (eCSSUnit_String == pv.GetUnit()) {
          pv.GetStringValue(spec.mProperty);
        }
      }
      if (eCSSUnit_Null != aDisplayData.mTransitionDuration.GetUnit()) {
        spec.mDurationMs = RZTimeToMs(RZGetListItem(aDisplayData.mTransitionDuration, i));
        if (spec.mDurationMs < 0) {
          spec.mDurationMs = 0;
        }
      }
      if (eCSSUnit_Null != aDisplayData.mTransitionDelay.GetUnit()) {
        spec.mDelayMs = RZTimeToMs(RZGetListItem(aDisplayData.mTransitionDelay, i));
      }
      data->mTransitions.AppendElement(spec);
    }
  }

  if (hasAnim) {
    PRUint32 count = RZGetListCount(aDisplayData.mAnimationName);
    if (count == 0) {
      count = 1;
    }
    PRUint32 i;
    for (i = 0; i < count; i++) {
      nsRZAnimationSpec spec;
      spec.mName.AssignLiteral("none");
      spec.mDurationMs = 0;
      spec.mDelayMs = 0;
      spec.mIterations = 1.0f;
      spec.mPaused = PR_FALSE;

      if (eCSSUnit_Null != aDisplayData.mAnimationName.GetUnit()) {
        const nsCSSValue& nv = RZGetListItem(aDisplayData.mAnimationName, i);
        if (eCSSUnit_None == nv.GetUnit()) {
          spec.mName.AssignLiteral("none");
        } else if (eCSSUnit_String == nv.GetUnit()) {
          nv.GetStringValue(spec.mName);
        }
      }
      if (eCSSUnit_Null != aDisplayData.mAnimationDuration.GetUnit()) {
        spec.mDurationMs = RZTimeToMs(RZGetListItem(aDisplayData.mAnimationDuration, i));
        if (spec.mDurationMs < 0) {
          spec.mDurationMs = 0;
        }
      }
      if (eCSSUnit_Null != aDisplayData.mAnimationDelay.GetUnit()) {
        spec.mDelayMs = RZTimeToMs(RZGetListItem(aDisplayData.mAnimationDelay, i));
      }
      if (eCSSUnit_Null != aDisplayData.mAnimationIterationCount.GetUnit()) {
        const nsCSSValue& iv = RZGetListItem(aDisplayData.mAnimationIterationCount, i);
        if (eCSSUnit_Enumerated == iv.GetUnit() &&
            eCSSKeyword_infinite == iv.GetIntValue()) {
          spec.mIterations = -1.0f;
        } else if (eCSSUnit_Number == iv.GetUnit()) {
          spec.mIterations = iv.GetFloatValue();
        }
      }
      if (eCSSUnit_Null != aDisplayData.mAnimationPlayState.GetUnit()) {
        const nsCSSValue& sv = RZGetListItem(aDisplayData.mAnimationPlayState, i);
        if (eCSSUnit_Enumerated == sv.GetUnit() &&
            NS_STYLE_ANIMATION_PLAY_STATE_PAUSED == sv.GetIntValue()) {
          spec.mPaused = PR_TRUE;
        }
      }
      data->mAnimations.AppendElement(spec);
    }
  }

  nsRZAnimData::ReleaseRef(aDisplay->mAnimData);
  aDisplay->mAnimData = data;
}

// ---------------------------------------------------------------------------
// nsRZAnimationManager
// ---------------------------------------------------------------------------

nsRZAnimationManager::nsRZAnimationManager(nsPresContext* aPresContext)
  : mPresContext(aPresContext),
    mNextId(1)
{
}

nsRZAnimationManager::~nsRZAnimationManager()
{
  Shutdown();
}

void
nsRZAnimationManager::Shutdown()
{
  mPresContext = nsnull;
  PRUint32 i;
  for (i = 0; i < mEntries.Length(); i++) {
    nsRZActiveAnimEntry* e = mEntries[i];
    if (e) {
      if (e->mCallback) {
        e->mCallback->Detach();
        e->mCallback = nsnull;
      }
      if (e->mTimer) {
        e->mTimer->Cancel();
        e->mTimer = nsnull;
      }
      e->mContent = nsnull;
      delete e;
    }
  }
  mEntries.Clear();
}

PRBool
nsRZAnimationManager::IsReducedMotion() const
{
  return nsContentUtils::GetBoolPref("layout.css.animations.reduced_motion", PR_FALSE);
}

PRBool
nsRZAnimationManager::HasActive(nsIContent* aContent,
                                PRBool aIsTransition,
                                const nsAString& aKey) const
{
  PRUint32 i;
  for (i = 0; i < mEntries.Length(); i++) {
    nsRZActiveAnimEntry* e = mEntries[i];
    if (e && e->mContent == aContent &&
        e->mIsTransition == aIsTransition &&
        e->mKey.Equals(aKey)) {
      return PR_TRUE;
    }
  }
  return PR_FALSE;
}

void
nsRZAnimationManager::CancelMatching(nsIContent* aContent,
                                     PRBool aIsTransition,
                                     const nsAString& aKey)
{
  PRInt32 i;
  for (i = PRInt32(mEntries.Length()) - 1; i >= 0; i--) {
    nsRZActiveAnimEntry* e = mEntries[PRUint32(i)];
    if (e && e->mContent == aContent &&
        e->mIsTransition == aIsTransition &&
        e->mKey.Equals(aKey)) {
      if (e->mCallback) {
        e->mCallback->Detach();
        e->mCallback = nsnull;
      }
      if (e->mTimer) {
        e->mTimer->Cancel();
        e->mTimer = nsnull;
      }
      e->mContent = nsnull;
      mEntries.RemoveElementAt(PRUint32(i));
      delete e;
    }
  }
}

void
nsRZAnimationManager::ScheduleEvent(nsIContent* aContent,
                                    PRBool aIsTransition,
                                    const nsAString& aKey,
                                    const nsAString& aEventType,
                                    PRUint32 aDelayMs)
{
  if (!mPresContext || !aContent) {
    return;
  }
  CancelMatching(aContent, aIsTransition, aKey);

  nsRZActiveAnimEntry* entry = new nsRZActiveAnimEntry();
  if (!entry) {
    return;
  }
  entry->mId = mNextId++;
  entry->mIsTransition = aIsTransition;
  entry->mContent = aContent;
  entry->mKey.Assign(aKey);
  entry->mEventType.Assign(aEventType);

  entry->mCallback = new nsRZAnimTimerCallback(this, entry->mId);
  entry->mTimer = do_CreateInstance("@mozilla.org/timer;1");
  if (!entry->mCallback || !entry->mTimer) {
    delete entry;
    return;
  }

  PRUint32 fireMs = aDelayMs;
  if (IsReducedMotion() && fireMs > 10) {
    fireMs = 10;
  }
  if (fireMs < 1) {
    fireMs = 1;
  }

  mEntries.AppendElement(entry);
  nsresult rv = entry->mTimer->InitWithCallback(entry->mCallback, fireMs,
                                                nsITimer::TYPE_ONE_SHOT);
  if (NS_FAILED(rv)) {
    CancelMatching(aContent, aIsTransition, aKey);
  }
}

void
nsRZAnimationManager::OnTimerFired(PRUint32 aEntryId)
{
  if (!mPresContext || !mPresContext->GetPresShell()) {
    return;
  }

  nsRZActiveAnimEntry* found = nsnull;
  PRUint32 foundIdx = 0;
  PRUint32 i;
  for (i = 0; i < mEntries.Length(); i++) {
    if (mEntries[i] && mEntries[i]->mId == aEntryId) {
      found = mEntries[i];
      foundIdx = i;
      break;
    }
  }
  if (!found) {
    return;
  }

  nsCOMPtr<nsIContent> content = found->mContent;
  nsAutoString eventType(found->mEventType);

  if (found->mCallback) {
    found->mCallback->Detach();
    found->mCallback = nsnull;
  }
  if (found->mTimer) {
    found->mTimer->Cancel();
    found->mTimer = nsnull;
  }
  found->mContent = nsnull;
  mEntries.RemoveElementAt(foundIdx);
  delete found;

  if (!content || !content->IsInDoc()) {
    return;
  }
  nsCOMPtr<nsIDocument> doc = content->GetCurrentDoc();
  if (!doc) {
    return;
  }
  nsCOMPtr<nsIDOMDocumentEvent> docEvent = do_QueryInterface(doc);
  nsCOMPtr<nsIDOMEventTarget> target = do_QueryInterface(content);
  if (docEvent && target) {
    nsCOMPtr<nsIDOMEvent> domEvent;
    docEvent->CreateEvent(NS_LITERAL_STRING("Events"), getter_AddRefs(domEvent));
    if (domEvent) {
      domEvent->InitEvent(eventType, PR_TRUE, PR_TRUE);
      PRBool dummy = PR_FALSE;
      target->DispatchEvent(domEvent, &dummy);
    }
  }
}

static PRBool
RZCheckPropertyChanged(const nsAString& aPropName,
                       nsStyleContext* aOld,
                       nsStyleContext* aNew)
{
  const nsStyleDisplay* oldDisp = aOld->GetStyleDisplay();
  const nsStyleDisplay* newDisp = aNew->GetStyleDisplay();
  const nsStyleColor* oldCol = aOld->GetStyleColor();
  const nsStyleColor* newCol = aNew->GetStyleColor();
  const nsStyleBackground* oldBg = aOld->GetStyleBackground();
  const nsStyleBackground* newBg = aNew->GetStyleBackground();
  const nsStylePosition* oldPos = aOld->GetStylePosition();
  const nsStylePosition* newPos = aNew->GetStylePosition();

  if (aPropName.LowerCaseEqualsLiteral("opacity")) {
    return oldDisp->mOpacity != newDisp->mOpacity;
  }
  if (aPropName.LowerCaseEqualsLiteral("color")) {
    return oldCol->mColor != newCol->mColor;
  }
  if (aPropName.LowerCaseEqualsLiteral("background-color")) {
    return oldBg->mBackgroundColor != newBg->mBackgroundColor;
  }
  if (aPropName.LowerCaseEqualsLiteral("width")) {
    return oldPos->mWidth != newPos->mWidth;
  }
  if (aPropName.LowerCaseEqualsLiteral("height")) {
    return oldPos->mHeight != newPos->mHeight;
  }
  if (aPropName.LowerCaseEqualsLiteral("left")) {
    nsStyleCoord oldLeft, newLeft;
    return oldPos->mOffset.GetLeft(oldLeft) != newPos->mOffset.GetLeft(newLeft);
  }
  if (aPropName.LowerCaseEqualsLiteral("top")) {
    nsStyleCoord oldTop, newTop;
    return oldPos->mOffset.GetTop(oldTop) != newPos->mOffset.GetTop(newTop);
  }
  if (aPropName.LowerCaseEqualsLiteral("transform")) {
    return oldDisp->mTransform != newDisp->mTransform;
  }
  if (aPropName.LowerCaseEqualsLiteral("visibility")) {
    return aOld->GetStyleVisibility()->mVisible !=
           aNew->GetStyleVisibility()->mVisible;
  }
  if (aPropName.LowerCaseEqualsLiteral("all")) {
    nsStyleCoord oldLeft, newLeft, oldTop, newTop;
    return (oldDisp->mOpacity != newDisp->mOpacity ||
            oldCol->mColor != newCol->mColor ||
            oldBg->mBackgroundColor != newBg->mBackgroundColor ||
            oldPos->mWidth != newPos->mWidth ||
            oldPos->mHeight != newPos->mHeight ||
            oldPos->mOffset.GetLeft(oldLeft) != newPos->mOffset.GetLeft(newLeft) ||
            oldPos->mOffset.GetTop(oldTop) != newPos->mOffset.GetTop(newTop) ||
            oldDisp->mTransform != newDisp->mTransform);
  }
  return PR_FALSE;
}

void
nsRZAnimationManager::ProcessStyleChange(nsIContent* aContent,
                                           nsStyleContext* aOldContext,
                                           nsStyleContext* aNewContext)
{
  if (!mPresContext || !aContent || !aOldContext || !aNewContext) {
    return;
  }
  const nsStyleDisplay* newDisp = aNewContext->GetStyleDisplay();
  const nsRZAnimData* animData = newDisp ? newDisp->mAnimData : nsnull;
  if (!animData) {
    return;
  }

  PRUint32 i;
  for (i = 0; i < animData->mTransitions.Length(); i++) {
    const nsRZTransitionSpec& tr = animData->mTransitions[i];
    if (tr.mProperty.LowerCaseEqualsLiteral("none")) {
      continue;
    }
    PRInt32 totalMs = tr.mDurationMs + tr.mDelayMs;
    if (tr.mDurationMs > 0 && totalMs > 0) {
      if (RZCheckPropertyChanged(tr.mProperty, aOldContext, aNewContext)) {
        ScheduleEvent(aContent, PR_TRUE, tr.mProperty,
                      NS_LITERAL_STRING("transitionend"),
                      PRUint32(totalMs));
      }
    }
  }

  ProcessInitialAnimations(aContent, aNewContext);
}

void
nsRZAnimationManager::ProcessInitialAnimations(nsIContent* aContent,
                                               nsStyleContext* aContext)
{
  if (!mPresContext || !aContent || !aContext) {
    return;
  }
  const nsStyleDisplay* disp = aContext->GetStyleDisplay();
  const nsRZAnimData* animData = disp ? disp->mAnimData : nsnull;
  if (!animData) {
    return;
  }

  PRUint32 i;
  for (i = 0; i < animData->mAnimations.Length(); i++) {
    const nsRZAnimationSpec& an = animData->mAnimations[i];
    if (an.mName.LowerCaseEqualsLiteral("none") || an.mPaused ||
        an.mIterations < 0.0f) {
      continue;
    }
    if (HasActive(aContent, PR_FALSE, an.mName)) {
      continue;
    }
    PRInt32 totalMs = PRInt32(float(an.mDurationMs) * an.mIterations) + an.mDelayMs;
    if (totalMs < 0) {
      totalMs = 0;
    }
    ScheduleEvent(aContent, PR_FALSE, an.mName,
                  NS_LITERAL_STRING("animationend"),
                  PRUint32(totalMs));
  }
}
