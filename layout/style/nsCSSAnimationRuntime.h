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

#ifndef nsCSSAnimationRuntime_h_
#define nsCSSAnimationRuntime_h_

#include "nsString.h"
#include "nsTArray.h"
#include "nsCOMPtr.h"
#include "nsAutoPtr.h"
#include "nsITimer.h"

class nsIContent;
class nsPresContext;
class nsStyleContext;

struct nsRZTransitionSpec
{
  nsString mProperty;   // "all", "none", or property name
  PRInt32  mDurationMs; // >= 0
  PRInt32  mDelayMs;
};

struct nsRZAnimationSpec
{
  nsString mName;          // "none" or keyframes name
  PRInt32  mDurationMs;    // >= 0
  PRInt32  mDelayMs;
  float    mIterations;    // < 0 means infinite
  PRBool   mPaused;
};

struct nsRZAnimData
{
  nsRZAnimData() : mRefCnt(0) {}

  nsrefcnt AddRef() { return ++mRefCnt; }
  nsrefcnt Release() {
    nsrefcnt r = --mRefCnt;
    if (r == 0) {
      delete this;
    }
    return r;
  }

  static void ReleaseRef(nsRZAnimData*& aPtr) {
    if (aPtr) {
      aPtr->Release();
      aPtr = nsnull;
    }
  }

  nsTArray<nsRZTransitionSpec> mTransitions;
  nsTArray<nsRZAnimationSpec>  mAnimations;

private:
  nsrefcnt mRefCnt;
};

class nsRZAnimationManager;

class nsRZAnimTimerCallback : public nsITimerCallback
{
public:
  nsRZAnimTimerCallback(nsRZAnimationManager* aManager, PRUint32 aEntryId)
    : mManager(aManager), mEntryId(aEntryId) {}

  NS_DECL_ISUPPORTS
  NS_DECL_NSITIMERCALLBACK

  void Detach() { mManager = nsnull; }

protected:
  virtual ~nsRZAnimTimerCallback() {}

private:
  nsRZAnimationManager* mManager;
  PRUint32 mEntryId;
};

struct nsRZActiveAnimEntry
{
  PRUint32 mId;
  PRBool   mIsTransition;
  nsCOMPtr<nsIContent> mContent;
  nsString mKey;       // property name or animation name
  nsString mEventType; // "transitionend" or "animationend"
  nsCOMPtr<nsITimer> mTimer;
  nsRefPtr<nsRZAnimTimerCallback> mCallback;
};

class nsRZAnimationManager
{
public:
  nsRZAnimationManager(nsPresContext* aPresContext);
  ~nsRZAnimationManager();

  void Shutdown();

  void ProcessStyleChange(nsIContent* aContent,
                          nsStyleContext* aOldContext,
                          nsStyleContext* aNewContext);

  void ProcessInitialAnimations(nsIContent* aContent,
                                nsStyleContext* aContext);

  void OnTimerFired(PRUint32 aEntryId);

private:
  void ScheduleEvent(nsIContent* aContent,
                     PRBool aIsTransition,
                     const nsAString& aKey,
                     const nsAString& aEventType,
                     PRUint32 aDelayMs);
  void CancelMatching(nsIContent* aContent,
                      PRBool aIsTransition,
                      const nsAString& aKey);
  PRBool HasActive(nsIContent* aContent,
                   PRBool aIsTransition,
                   const nsAString& aKey) const;
  PRBool IsReducedMotion() const;

  nsPresContext* mPresContext;
  PRUint32 mNextId;
  nsTArray<nsRZActiveAnimEntry*> mEntries;
};

#endif /* nsCSSAnimationRuntime_h_ */
