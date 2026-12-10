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
 * The Original Code is RetroZilla code.
 *
 * The Initial Developer of the Original Code is
 * the RetroZilla contributors.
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
 * under the terms of either of the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef nsRZFormValidation_h__
#define nsRZFormValidation_h__

#include "nsIDOMValidityState.h"
#include "nsIClassInfo.h"
#include "nsAutoPtr.h"
#include "nsString.h"
#include "nsIContent.h"

class nsRZControlValidation;
class nsIDocument;

struct nsRZValidityFlags
{
  PRBool valueMissing;
  PRBool typeMismatch;
  PRBool patternMismatch;
  PRBool tooLong;
  PRBool rangeUnderflow;
  PRBool rangeOverflow;
  PRBool stepMismatch;
  PRBool badInput;
  PRBool customError;
  PRBool valid;

  nsRZValidityFlags()
    : valueMissing(PR_FALSE),
      typeMismatch(PR_FALSE),
      patternMismatch(PR_FALSE),
      tooLong(PR_FALSE),
      rangeUnderflow(PR_FALSE),
      rangeOverflow(PR_FALSE),
      stepMismatch(PR_FALSE),
      badInput(PR_FALSE),
      customError(PR_FALSE),
      valid(PR_TRUE)
  {}
};

/**
 * XPCOM ValidityState implementation. Holds a non-owning pointer to its
 * owning control and validation state; Disconnect() MUST be called from the
 * control destructor so JS references outliving the element never dangle.
 */
class nsRZValidityState : public nsIDOMValidityState,
                          public nsIClassInfo
{
public:
  nsRZValidityState(nsIContent* aElement, nsRZControlValidation* aOwner);
  virtual ~nsRZValidityState();

  NS_DECL_ISUPPORTS
  NS_DECL_NSIDOMVALIDITYSTATE
  NS_DECL_NSICLASSINFO

  void Disconnect();

private:
  void ComputeFlags(nsRZValidityFlags& aFlags) const;

  nsIContent* mElement;
  nsRZControlValidation* mOwner;
};

/**
 * Embedded by value in form control elements (input, select, textarea, button).
 * Automatically disconnects any live ValidityState object upon destruction.
 */
class nsRZControlValidation
{
public:
  nsRZControlValidation();
  ~nsRZControlValidation();

  nsresult GetWillValidate(nsIContent* aElement, PRBool* aWillValidate) const;
  nsresult GetValidity(nsIContent* aElement, nsIDOMValidityState** aValidity);
  nsresult GetValidationMessage(nsIContent* aElement, nsAString& aMessage) const;
  nsresult CheckValidity(nsIContent* aElement, PRBool* aValid) const;
  nsresult ReportValidity(nsIContent* aElement, PRBool* aValid) const;
  nsresult SetCustomValidity(const nsAString& aError);

  const nsString& CustomValidity() const { return mCustomValidity; }

private:
  nsString mCustomValidity;
  nsRefPtr<nsRZValidityState> mValidity;
};

class nsRZFormValidation
{
public:
  static PRBool IsValidationEnabled();

  /**
   * Returns PR_TRUE if aElement is disabled either by its own disabled
   * attribute or by an ancestor <fieldset disabled> (excluding controls inside
   * that fieldset's first <legend> child).
   */
  static PRBool IsControlDisabled(const nsIContent* aElement);

  /**
   * Returns PR_TRUE if aElement is disabled specifically by an ancestor
   * <fieldset disabled> (outside its first <legend> child).
   */
  static PRBool IsDisabledByFieldSet(const nsIContent* aElement);

  /**
   * Notifies ContentStatesChanged(NS_EVENT_STATE_DISABLED |
   * NS_EVENT_STATE_ENABLED) for all form control descendants of aFieldSet.
   */
  static void NotifyFieldSetDisabledChanged(nsIContent* aFieldSet,
                                            nsIDocument* aDoc);

  static PRBool WillValidate(const nsIContent* aElement);
  static void ComputeValidity(const nsIContent* aElement,
                              const nsString& aCustomValidity,
                              nsRZValidityFlags& aFlags);
  static void GetValidationMessage(const nsIContent* aElement,
                                   const nsString& aCustomValidity,
                                   nsAString& aMessage);
  static PRBool DispatchInvalidEvent(nsIContent* aElement,
                                     PRBool* aDefaultActionEnabled);
};

#define RZ_IMPL_FORM_VALIDATION_METHODS(_class, _member)                    \
NS_IMETHODIMP                                                               \
_class::GetWillValidate(PRBool* aWillValidate)                              \
{                                                                           \
  return _member.GetWillValidate(this, aWillValidate);                      \
}                                                                           \
NS_IMETHODIMP                                                               \
_class::GetValidity(nsIDOMValidityState** aValidity)                        \
{                                                                           \
  return _member.GetValidity(this, aValidity);                              \
}                                                                           \
NS_IMETHODIMP                                                               \
_class::GetValidationMessage(nsAString& aValidationMessage)                 \
{                                                                           \
  return _member.GetValidationMessage(this, aValidationMessage);            \
}                                                                           \
NS_IMETHODIMP                                                               \
_class::CheckValidity(PRBool* aValid)                                       \
{                                                                           \
  return _member.CheckValidity(this, aValid);                               \
}                                                                           \
NS_IMETHODIMP                                                               \
_class::ReportValidity(PRBool* aValid)                                      \
{                                                                           \
  return _member.ReportValidity(this, aValid);                              \
}                                                                           \
NS_IMETHODIMP                                                               \
_class::SetCustomValidity(const nsAString& aError)                          \
{                                                                           \
  return _member.SetCustomValidity(aError);                                 \
}

#endif /* nsRZFormValidation_h__ */
