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

#include "nsRZFormValidation.h"
#include "nsHTMLAtoms.h"
#include "nsIFormControl.h"
#include "nsIForm.h"
#include "nsIDOMHTMLInputElement.h"
#include "nsIDOMHTMLSelectElement.h"
#include "nsIDOMHTMLTextAreaElement.h"
#include "nsIDOMHTMLFormElement.h"
#include "nsIDOMHTMLCollection.h"
#include "nsIDOMHTMLOptionElement.h"
#include "nsIDOMDocumentEvent.h"
#include "nsIDOMEvent.h"
#include "nsIDOMEventTarget.h"
#include "nsIDOMNSHTMLElement.h"
#include "nsIDocument.h"
#include "nsIEventStateManager.h"
#include "nsContentUtils.h"
#include "nsIScriptGlobalObject.h"
#include "nsIScriptContext.h"
#include "nsIJSContextStack.h"
#include "nsIProgrammingLanguage.h"
#include "nsMemory.h"
#include "jsapi.h"
#include <math.h>
#include <stdlib.h>

// ----------------------------------------------------------------------
// Helper utilities
// ----------------------------------------------------------------------

static PRBool
GetHtmlAttr(const nsIContent* aEl, nsIAtom* aAtom, nsAString& aOut)
{
  if (!aEl || !aEl->HasAttr(kNameSpaceID_None, aAtom)) {
    aOut.Truncate();
    return PR_FALSE;
  }
  aEl->GetAttr(kNameSpaceID_None, aAtom, aOut);
  return PR_TRUE;
}

static PRBool
ParseDoubleStrict(const nsAString& aStr, double* aOut)
{
  nsCAutoString utf8;
  CopyUTF16toUTF8(aStr, utf8);
  utf8.Trim(" \t\r\n");
  if (utf8.IsEmpty()) {
    return PR_FALSE;
  }
  const char* start = utf8.get();
  char* end = nsnull;
  double val = strtod(start, &end);
  if (end == start || *end != '\0') {
    return PR_FALSE;
  }
  // Reject NaN / Inf per HTML5 finite number rules
  if (val != val || (val - val) != 0.0) {
    return PR_FALSE;
  }
  *aOut = val;
  return PR_TRUE;
}

static PRBool
IsValidEmail(const nsAString& aVal)
{
  nsAutoString val(aVal);
  PRInt32 atPos = val.FindChar(PRUnichar('@'));
  if (atPos <= 0 || atPos >= (PRInt32)val.Length() - 1) {
    return PR_FALSE;
  }
  // Ensure no second '@' and no whitespace
  PRUint32 i;
  for (i = 0; i < val.Length(); ++i) {
    PRUnichar ch = val.CharAt(i);
    if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') {
      return PR_FALSE;
    }
    if (ch == '@' && (PRInt32)i != atPos) {
      return PR_FALSE;
    }
  }
  PRUnichar firstDomain = val.CharAt(atPos + 1);
  PRUnichar lastDomain = val.CharAt(val.Length() - 1);
  if (firstDomain == '.' || lastDomain == '.') {
    return PR_FALSE;
  }
  return PR_TRUE;
}

static PRBool
IsValidUrl(const nsAString& aVal)
{
  nsAutoString val(aVal);
  PRInt32 colon = val.FindChar(PRUnichar(':'));
  if (colon <= 0) {
    return PR_FALSE;
  }
  PRUnichar first = val.CharAt(0);
  if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) {
    return PR_FALSE;
  }
  PRInt32 i;
  for (i = 1; i < colon; ++i) {
    PRUnichar ch = val.CharAt(i);
    PRBool ok = (ch >= 'a' && ch <= 'z') ||
                (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') ||
                ch == '+' || ch == '-' || ch == '.';
    if (!ok) {
      return PR_FALSE;
    }
  }
  return PR_TRUE;
}

static PRBool
MatchesPattern(const nsIContent* aElement,
               const nsAString& aPattern,
               const nsAString& aValue)
{
  JSContext* cx = nsnull;
  nsIDocument* doc = aElement->GetOwnerDoc();
  if (doc) {
    nsIScriptGlobalObject* sgo = doc->GetScriptGlobalObject();
    if (sgo) {
      nsIScriptContext* scx = sgo->GetContext();
      if (scx) {
        cx = NS_STATIC_CAST(JSContext*, scx->GetNativeContext());
      }
    }
  }
  if (!cx) {
    return PR_TRUE;
  }

  nsAutoString anchored;
  anchored.AssignLiteral("^(?:");
  anchored.Append(aPattern);
  anchored.AppendLiteral(")$");

  JS_BeginRequest(cx);
  JSExceptionState* excState = JS_SaveExceptionState(cx);
  if (!JS_EnterLocalRootScope(cx)) {
    JS_RestoreExceptionState(cx, excState);
    JS_EndRequest(cx);
    return PR_TRUE;
  }

  PRBool matched = PR_TRUE;
  JSObject* reObj = JS_NewUCRegExpObject(
    cx,
    NS_CONST_CAST(jschar*, NS_REINTERPRET_CAST(const jschar*, anchored.get())),
    anchored.Length(),
    0);

  if (!reObj) {
    // Per HTML5, an invalid pattern attribute is ignored (does not fail).
    JS_ClearPendingException(cx);
  } else {
    nsAutoString valCopy(aValue);
    JSString* jsStr = JS_NewUCStringCopyN(
      cx,
      NS_REINTERPRET_CAST(const jschar*, valCopy.get()),
      valCopy.Length());
    if (jsStr) {
      jsval arg = STRING_TO_JSVAL(jsStr);
      jsval rval = JSVAL_VOID;
      if (JS_CallFunctionName(cx, reObj, "test", 1, &arg, &rval)) {
        if (JSVAL_IS_BOOLEAN(rval)) {
          matched = JSVAL_TO_BOOLEAN(rval) ? PR_TRUE : PR_FALSE;
        }
      } else {
        JS_ClearPendingException(cx);
      }
    }
  }

  JS_LeaveLocalRootScope(cx);
  JS_RestoreExceptionState(cx, excState);
  JS_EndRequest(cx);
  return matched;
}

static PRBool
IsRadioGroupChecked(const nsIContent* aRadio)
{
  nsAutoString name;
  aRadio->GetAttr(kNameSpaceID_None, nsHTMLAtoms::name, name);
  if (name.IsEmpty()) {
    return PR_FALSE;
  }

  nsCOMPtr<nsIFormControl> fc = do_QueryInterface(NS_CONST_CAST(nsIContent*, aRadio));
  if (!fc) {
    return PR_FALSE;
  }
  nsCOMPtr<nsIDOMHTMLFormElement> domForm;
  fc->GetForm(getter_AddRefs(domForm));
  if (!domForm) {
    return PR_FALSE;
  }

  nsCOMPtr<nsIDOMHTMLCollection> elements;
  domForm->GetElements(getter_AddRefs(elements));
  if (!elements) {
    return PR_FALSE;
  }

  PRUint32 count = 0;
  elements->GetLength(&count);
  PRUint32 i;
  for (i = 0; i < count; ++i) {
    nsCOMPtr<nsIDOMNode> node;
    elements->Item(i, getter_AddRefs(node));
    nsCOMPtr<nsIDOMHTMLInputElement> input = do_QueryInterface(node);
    if (!input) {
      continue;
    }
    nsAutoString otherType;
    input->GetType(otherType);
    if (!otherType.LowerCaseEqualsLiteral("radio")) {
      continue;
    }
    nsAutoString otherName;
    input->GetName(otherName);
    if (!otherName.Equals(name)) {
      continue;
    }
    PRBool checked = PR_FALSE;
    input->GetChecked(&checked);
    if (checked) {
      return PR_TRUE;
    }
  }
  return PR_FALSE;
}

static const nsIContent*
FindFirstLegendChild(const nsIContent* aFieldSet)
{
  PRUint32 count = aFieldSet->GetChildCount();
  PRUint32 i;
  for (i = 0; i < count; ++i) {
    nsIContent* child = aFieldSet->GetChildAt(i);
    if (child && child->IsContentOfType(nsIContent::eHTML) &&
        child->Tag() == nsHTMLAtoms::legend) {
      return child;
    }
  }
  return nsnull;
}

// ----------------------------------------------------------------------
// nsRZValidityState
// ----------------------------------------------------------------------

NS_IMPL_ISUPPORTS2(nsRZValidityState, nsIDOMValidityState, nsIClassInfo)

nsRZValidityState::nsRZValidityState(nsIContent* aElement,
                                     nsRZControlValidation* aOwner)
  : mElement(aElement),
    mOwner(aOwner)
{
}

nsRZValidityState::~nsRZValidityState()
{
}

void
nsRZValidityState::Disconnect()
{
  mElement = nsnull;
  mOwner = nsnull;
}

void
nsRZValidityState::ComputeFlags(nsRZValidityFlags& aFlags) const
{
  if (!mElement || !mOwner) {
    aFlags = nsRZValidityFlags();
    return;
  }
  nsRZFormValidation::ComputeValidity(mElement,
                                      mOwner->CustomValidity(),
                                      aFlags);
}

NS_IMETHODIMP
nsRZValidityState::GetValueMissing(PRBool* aValueMissing)
{
  NS_ENSURE_ARG_POINTER(aValueMissing);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aValueMissing = flags.valueMissing;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetTypeMismatch(PRBool* aTypeMismatch)
{
  NS_ENSURE_ARG_POINTER(aTypeMismatch);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aTypeMismatch = flags.typeMismatch;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetPatternMismatch(PRBool* aPatternMismatch)
{
  NS_ENSURE_ARG_POINTER(aPatternMismatch);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aPatternMismatch = flags.patternMismatch;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetTooLong(PRBool* aTooLong)
{
  NS_ENSURE_ARG_POINTER(aTooLong);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aTooLong = flags.tooLong;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetRangeUnderflow(PRBool* aRangeUnderflow)
{
  NS_ENSURE_ARG_POINTER(aRangeUnderflow);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aRangeUnderflow = flags.rangeUnderflow;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetRangeOverflow(PRBool* aRangeOverflow)
{
  NS_ENSURE_ARG_POINTER(aRangeOverflow);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aRangeOverflow = flags.rangeOverflow;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetStepMismatch(PRBool* aStepMismatch)
{
  NS_ENSURE_ARG_POINTER(aStepMismatch);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aStepMismatch = flags.stepMismatch;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetBadInput(PRBool* aBadInput)
{
  NS_ENSURE_ARG_POINTER(aBadInput);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aBadInput = flags.badInput;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetCustomError(PRBool* aCustomError)
{
  NS_ENSURE_ARG_POINTER(aCustomError);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aCustomError = flags.customError;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetValid(PRBool* aValid)
{
  NS_ENSURE_ARG_POINTER(aValid);
  nsRZValidityFlags flags;
  ComputeFlags(flags);
  *aValid = flags.valid;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetInterfaces(PRUint32* aCount, nsIID*** aArray)
{
  *aCount = 0;
  *aArray = nsnull;
  nsIID** array = NS_STATIC_CAST(nsIID**, nsMemory::Alloc(sizeof(nsIID*)));
  NS_ENSURE_TRUE(array, NS_ERROR_OUT_OF_MEMORY);
  array[0] = NS_STATIC_CAST(nsIID*,
               nsMemory::Clone(&NS_GET_IID(nsIDOMValidityState),
                               sizeof(nsIID)));
  if (!array[0]) {
    nsMemory::Free(array);
    return NS_ERROR_OUT_OF_MEMORY;
  }
  *aCount = 1;
  *aArray = array;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetHelperForLanguage(PRUint32 aLanguage,
                                        nsISupports** aHelper)
{
  *aHelper = nsnull;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetContractID(char** aContractID)
{
  *aContractID = nsnull;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetClassDescription(char** aClassDescription)
{
  *aClassDescription = nsnull;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetClassID(nsCID** aClassID)
{
  *aClassID = nsnull;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetImplementationLanguage(PRUint32* aLanguage)
{
  *aLanguage = nsIProgrammingLanguage::CPLUSPLUS;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetFlags(PRUint32* aFlags)
{
  *aFlags = nsIClassInfo::DOM_OBJECT;
  return NS_OK;
}

NS_IMETHODIMP
nsRZValidityState::GetClassIDNoAlloc(nsCID* aClassIDNoAlloc)
{
  return NS_ERROR_NOT_AVAILABLE;
}

// ----------------------------------------------------------------------
// nsRZControlValidation
// ----------------------------------------------------------------------

nsRZControlValidation::nsRZControlValidation()
{
}

nsRZControlValidation::~nsRZControlValidation()
{
  if (mValidity) {
    mValidity->Disconnect();
    mValidity = nsnull;
  }
}

nsresult
nsRZControlValidation::GetWillValidate(nsIContent* aElement,
                                       PRBool* aWillValidate) const
{
  NS_ENSURE_ARG_POINTER(aWillValidate);
  *aWillValidate = nsRZFormValidation::WillValidate(aElement);
  return NS_OK;
}

nsresult
nsRZControlValidation::GetValidity(nsIContent* aElement,
                                   nsIDOMValidityState** aValidity)
{
  NS_ENSURE_ARG_POINTER(aValidity);
  *aValidity = nsnull;
  if (!mValidity) {
    mValidity = new nsRZValidityState(aElement, this);
    NS_ENSURE_TRUE(mValidity, NS_ERROR_OUT_OF_MEMORY);
  }
  NS_ADDREF(*aValidity = mValidity);
  return NS_OK;
}

nsresult
nsRZControlValidation::GetValidationMessage(nsIContent* aElement,
                                            nsAString& aMessage) const
{
  nsRZFormValidation::GetValidationMessage(aElement, mCustomValidity, aMessage);
  return NS_OK;
}

nsresult
nsRZControlValidation::CheckValidity(nsIContent* aElement,
                                     PRBool* aValid) const
{
  NS_ENSURE_ARG_POINTER(aValid);
  if (!nsRZFormValidation::WillValidate(aElement)) {
    *aValid = PR_TRUE;
    return NS_OK;
  }
  nsRZValidityFlags flags;
  nsRZFormValidation::ComputeValidity(aElement, mCustomValidity, flags);
  if (flags.valid) {
    *aValid = PR_TRUE;
    return NS_OK;
  }
  PRBool defaultAction = PR_TRUE;
  nsRZFormValidation::DispatchInvalidEvent(aElement, &defaultAction);
  *aValid = PR_FALSE;
  return NS_OK;
}

nsresult
nsRZControlValidation::ReportValidity(nsIContent* aElement,
                                      PRBool* aValid) const
{
  NS_ENSURE_ARG_POINTER(aValid);
  if (!nsRZFormValidation::WillValidate(aElement)) {
    *aValid = PR_TRUE;
    return NS_OK;
  }
  nsRZValidityFlags flags;
  nsRZFormValidation::ComputeValidity(aElement, mCustomValidity, flags);
  if (flags.valid) {
    *aValid = PR_TRUE;
    return NS_OK;
  }
  PRBool defaultAction = PR_TRUE;
  nsRZFormValidation::DispatchInvalidEvent(aElement, &defaultAction);
  if (defaultAction) {
    nsCOMPtr<nsIDOMNSHTMLElement> nsElem = do_QueryInterface(aElement);
    if (nsElem) {
      nsElem->Focus();
    }
  }
  *aValid = PR_FALSE;
  return NS_OK;
}

nsresult
nsRZControlValidation::SetCustomValidity(const nsAString& aError)
{
  mCustomValidity = aError;
  return NS_OK;
}

// ----------------------------------------------------------------------
// nsRZFormValidation
// ----------------------------------------------------------------------

PRBool
nsRZFormValidation::IsValidationEnabled()
{
  return nsContentUtils::GetBoolPref("dom.forms.validation.enabled", PR_TRUE);
}

PRBool
nsRZFormValidation::IsDisabledByFieldSet(const nsIContent* aElement)
{
  if (!aElement) {
    return PR_FALSE;
  }
  const nsIContent* prev = aElement;
  const nsIContent* cur = aElement->GetParent();
  while (cur) {
    if (cur->IsContentOfType(nsIContent::eHTML) &&
        cur->Tag() == nsHTMLAtoms::fieldset &&
        cur->HasAttr(kNameSpaceID_None, nsHTMLAtoms::disabled)) {
      const nsIContent* firstLegend = FindFirstLegendChild(cur);
      if (!firstLegend || prev != firstLegend) {
        return PR_TRUE;
      }
    }
    prev = cur;
    cur = cur->GetParent();
  }
  return PR_FALSE;
}

PRBool
nsRZFormValidation::IsControlDisabled(const nsIContent* aElement)
{
  if (!aElement) {
    return PR_FALSE;
  }
  if (aElement->HasAttr(kNameSpaceID_None, nsHTMLAtoms::disabled)) {
    return PR_TRUE;
  }
  return IsDisabledByFieldSet(aElement);
}

static void
NotifyFieldSetDescendants(nsIContent* aNode,
                          const nsIContent* aSkipSubtree,
                          nsIDocument* aDoc)
{
  PRUint32 count = aNode->GetChildCount();
  PRUint32 i;
  for (i = 0; i < count; ++i) {
    nsIContent* child = aNode->GetChildAt(i);
    if (!child || child == aSkipSubtree) {
      continue;
    }
    nsCOMPtr<nsIFormControl> fc = do_QueryInterface(child);
    if (fc) {
      aDoc->ContentStatesChanged(child, nsnull,
                                 NS_EVENT_STATE_DISABLED |
                                 NS_EVENT_STATE_ENABLED);
    }
    NotifyFieldSetDescendants(child, nsnull, aDoc);
  }
}

void
nsRZFormValidation::NotifyFieldSetDisabledChanged(nsIContent* aFieldSet,
                                                  nsIDocument* aDoc)
{
  if (!aFieldSet || !aDoc) {
    return;
  }
  const nsIContent* firstLegend = FindFirstLegendChild(aFieldSet);
  mozAutoDocUpdate(aDoc, UPDATE_CONTENT_STATE, PR_TRUE);
  NotifyFieldSetDescendants(aFieldSet, firstLegend, aDoc);
}

PRBool
nsRZFormValidation::WillValidate(const nsIContent* aElement)
{
  if (!aElement || !IsValidationEnabled()) {
    return PR_FALSE;
  }
  if (IsControlDisabled(aElement)) {
    return PR_FALSE;
  }
  if (aElement->HasAttr(kNameSpaceID_None, nsHTMLAtoms::readonly)) {
    return PR_FALSE;
  }
  nsCOMPtr<nsIFormControl> fc = do_QueryInterface(NS_CONST_CAST(nsIContent*, aElement));
  if (!fc) {
    return PR_FALSE;
  }
  PRInt32 fcType = fc->GetType();
  switch (fcType) {
    case NS_FORM_INPUT_HIDDEN:
    case NS_FORM_INPUT_RESET:
    case NS_FORM_INPUT_BUTTON:
    case NS_FORM_INPUT_SUBMIT:
    case NS_FORM_INPUT_IMAGE:
    case NS_FORM_BUTTON_BUTTON:
    case NS_FORM_BUTTON_RESET:
    case NS_FORM_FIELDSET:
    case NS_FORM_LABEL:
    case NS_FORM_LEGEND:
    case NS_FORM_OPTION:
    case NS_FORM_OPTGROUP:
    case NS_FORM_OBJECT:
      return PR_FALSE;
    default:
      return PR_TRUE;
  }
}

void
nsRZFormValidation::ComputeValidity(const nsIContent* aElement,
                                    const nsString& aCustomValidity,
                                    nsRZValidityFlags& aFlags)
{
  aFlags = nsRZValidityFlags();
  if (!aElement || !IsValidationEnabled()) {
    return;
  }

  aFlags.customError = !aCustomValidity.IsEmpty();

  nsCOMPtr<nsIFormControl> fc = do_QueryInterface(NS_CONST_CAST(nsIContent*, aElement));
  if (!fc) {
    aFlags.valid = !aFlags.customError;
    return;
  }

  PRInt32 fcType = fc->GetType();
  PRBool isRequired = aElement->HasAttr(kNameSpaceID_None, nsHTMLAtoms::required);

  if (fcType == NS_FORM_SELECT) {
    nsCOMPtr<nsIDOMHTMLSelectElement> sel =
      do_QueryInterface(NS_CONST_CAST(nsIContent*, aElement));
    if (sel && isRequired) {
      PRBool multiple = PR_FALSE;
      sel->GetMultiple(&multiple);
      PRInt32 selIdx = -1;
      sel->GetSelectedIndex(&selIdx);
      if (multiple) {
        if (selIdx < 0) {
          aFlags.valueMissing = PR_TRUE;
        }
      } else {
        nsAutoString val;
        sel->GetValue(val);
        if (selIdx < 0 || val.IsEmpty()) {
          aFlags.valueMissing = PR_TRUE;
        }
      }
    }
  } else if (fcType == NS_FORM_TEXTAREA) {
    nsCOMPtr<nsIDOMHTMLTextAreaElement> ta =
      do_QueryInterface(NS_CONST_CAST(nsIContent*, aElement));
    if (ta) {
      nsAutoString val;
      ta->GetValue(val);
      if (isRequired && val.IsEmpty()) {
        aFlags.valueMissing = PR_TRUE;
      }
      nsAutoString maxLenStr;
      if (GetHtmlAttr(aElement, nsHTMLAtoms::maxlength, maxLenStr)) {
        PRInt32 err = 0;
        PRInt32 maxLen = maxLenStr.ToInteger(&err);
        if (NS_SUCCEEDED(err) && maxLen >= 0 && val.Length() > (PRUint32)maxLen) {
          aFlags.tooLong = PR_TRUE;
        }
      }
    }
  } else if (fcType != NS_FORM_BUTTON_SUBMIT &&
             fcType != NS_FORM_BUTTON_BUTTON &&
             fcType != NS_FORM_BUTTON_RESET) {
    nsCOMPtr<nsIDOMHTMLInputElement> input =
      do_QueryInterface(NS_CONST_CAST(nsIContent*, aElement));
    if (input) {
      if (fcType == NS_FORM_INPUT_CHECKBOX) {
        if (isRequired) {
          PRBool checked = PR_FALSE;
          input->GetChecked(&checked);
          if (!checked) {
            aFlags.valueMissing = PR_TRUE;
          }
        }
      } else if (fcType == NS_FORM_INPUT_RADIO) {
        if (isRequired) {
          PRBool checked = PR_FALSE;
          input->GetChecked(&checked);
          if (!checked && !IsRadioGroupChecked(aElement)) {
            aFlags.valueMissing = PR_TRUE;
          }
        }
      } else {
        nsAutoString val;
        input->GetValue(val);

        if (isRequired &&
            fcType != NS_FORM_INPUT_RANGE &&
            fcType != NS_FORM_INPUT_COLOR &&
            fcType != NS_FORM_INPUT_HIDDEN &&
            fcType != NS_FORM_INPUT_SUBMIT &&
            fcType != NS_FORM_INPUT_RESET &&
            fcType != NS_FORM_INPUT_BUTTON &&
            fcType != NS_FORM_INPUT_IMAGE) {
          if (val.IsEmpty()) {
            aFlags.valueMissing = PR_TRUE;
          }
        }

        if (!val.IsEmpty()) {
          if (fcType == NS_FORM_INPUT_EMAIL) {
            if (!IsValidEmail(val)) {
              aFlags.typeMismatch = PR_TRUE;
            }
          } else if (fcType == NS_FORM_INPUT_URL) {
            if (!IsValidUrl(val)) {
              aFlags.typeMismatch = PR_TRUE;
            }
          }

          if (fcType == NS_FORM_INPUT_TEXT ||
              fcType == NS_FORM_INPUT_PASSWORD ||
              fcType == NS_FORM_INPUT_SEARCH ||
              fcType == NS_FORM_INPUT_URL ||
              fcType == NS_FORM_INPUT_TEL ||
              fcType == NS_FORM_INPUT_EMAIL) {
            nsAutoString pattern;
            if (GetHtmlAttr(aElement, nsHTMLAtoms::pattern, pattern)) {
              if (!MatchesPattern(aElement, pattern, val)) {
                aFlags.patternMismatch = PR_TRUE;
              }
            }
          }

          if (NS_IsFormInputTextLike(fcType)) {
            nsAutoString maxLenStr;
            if (GetHtmlAttr(aElement, nsHTMLAtoms::maxlength, maxLenStr)) {
              PRInt32 err = 0;
              PRInt32 maxLen = maxLenStr.ToInteger(&err);
              if (NS_SUCCEEDED(err) && maxLen >= 0 && val.Length() > (PRUint32)maxLen) {
                aFlags.tooLong = PR_TRUE;
              }
            }
          }

          if (fcType == NS_FORM_INPUT_NUMBER || fcType == NS_FORM_INPUT_RANGE) {
            double numVal = 0.0;
            if (!ParseDoubleStrict(val, &numVal)) {
              aFlags.badInput = PR_TRUE;
            } else {
              nsAutoString minStr, maxStr, stepStr;
              double minVal = 0.0;
              PRBool hasMin = GetHtmlAttr(aElement, nsHTMLAtoms::min, minStr) &&
                              ParseDoubleStrict(minStr, &minVal);
              if (hasMin && numVal < minVal) {
                aFlags.rangeUnderflow = PR_TRUE;
              }

              double maxVal = 0.0;
              PRBool hasMax = GetHtmlAttr(aElement, nsHTMLAtoms::max, maxStr) &&
                              ParseDoubleStrict(maxStr, &maxVal);
              if (hasMax && numVal > maxVal) {
                aFlags.rangeOverflow = PR_TRUE;
              }

              PRBool hasStepAttr = GetHtmlAttr(aElement, nsHTMLAtoms::step, stepStr);
              PRBool stepAny = hasStepAttr && stepStr.LowerCaseEqualsLiteral("any");
              if (!stepAny) {
                double stepVal = 1.0;
                PRBool validStep = PR_TRUE;
                if (hasStepAttr) {
                  validStep = ParseDoubleStrict(stepStr, &stepVal) && stepVal > 0.0;
                }
                if (validStep) {
                  double base = hasMin ? minVal : 0.0;
                  double diff = fabs(numVal - base);
                  double rem = fmod(diff, stepVal);
                  double eps = 1e-9 * stepVal;
                  if (rem > eps && (stepVal - rem) > eps) {
                    aFlags.stepMismatch = PR_TRUE;
                  }
                }
              }
            }
          } else if (fcType == NS_FORM_INPUT_DATE ||
                     fcType == NS_FORM_INPUT_TIME ||
                     fcType == NS_FORM_INPUT_DATETIME_LOCAL ||
                     fcType == NS_FORM_INPUT_MONTH ||
                     fcType == NS_FORM_INPUT_WEEK) {
            nsAutoString minStr, maxStr;
            if (GetHtmlAttr(aElement, nsHTMLAtoms::min, minStr) &&
                !minStr.IsEmpty() && val < minStr) {
              aFlags.rangeUnderflow = PR_TRUE;
            }
            if (GetHtmlAttr(aElement, nsHTMLAtoms::max, maxStr) &&
                !maxStr.IsEmpty() && val > maxStr) {
              aFlags.rangeOverflow = PR_TRUE;
            }
          }
        }
      }
    }
  }

  aFlags.valid = !(aFlags.valueMissing ||
                   aFlags.typeMismatch ||
                   aFlags.patternMismatch ||
                   aFlags.tooLong ||
                   aFlags.rangeUnderflow ||
                   aFlags.rangeOverflow ||
                   aFlags.stepMismatch ||
                   aFlags.badInput ||
                   aFlags.customError);
}

void
nsRZFormValidation::GetValidationMessage(const nsIContent* aElement,
                                         const nsString& aCustomValidity,
                                         nsAString& aMessage)
{
  aMessage.Truncate();
  if (!WillValidate(aElement)) {
    return;
  }
  nsRZValidityFlags flags;
  ComputeValidity(aElement, aCustomValidity, flags);
  if (flags.valid) {
    return;
  }
  if (flags.customError) {
    aMessage = aCustomValidity;
  } else if (flags.valueMissing) {
    aMessage.AssignLiteral("Please fill out this field.");
  } else if (flags.typeMismatch) {
    aMessage.AssignLiteral("Please enter a valid value.");
  } else if (flags.patternMismatch) {
    aMessage.AssignLiteral("Please match the requested format.");
  } else if (flags.tooLong) {
    aMessage.AssignLiteral("Please shorten this text.");
  } else if (flags.rangeUnderflow) {
    aMessage.AssignLiteral("Value must be greater than or equal to the minimum.");
  } else if (flags.rangeOverflow) {
    aMessage.AssignLiteral("Value must be less than or equal to the maximum.");
  } else if (flags.stepMismatch) {
    aMessage.AssignLiteral("Please enter a valid value.");
  } else if (flags.badInput) {
    aMessage.AssignLiteral("Please enter a number.");
  }
}

PRBool
nsRZFormValidation::DispatchInvalidEvent(nsIContent* aElement,
                                         PRBool* aDefaultActionEnabled)
{
  if (aDefaultActionEnabled) {
    *aDefaultActionEnabled = PR_TRUE;
  }
  if (!aElement) {
    return PR_FALSE;
  }
  nsIDocument* doc = aElement->GetCurrentDoc();
  if (!doc) {
    doc = aElement->GetOwnerDoc();
  }
  nsCOMPtr<nsIDOMDocumentEvent> docEvent = do_QueryInterface(doc);
  if (!docEvent) {
    return PR_FALSE;
  }
  nsCOMPtr<nsIDOMEvent> event;
  nsresult rv = docEvent->CreateEvent(NS_LITERAL_STRING("Events"),
                                      getter_AddRefs(event));
  if (NS_FAILED(rv) || !event) {
    return PR_FALSE;
  }
  rv = event->InitEvent(NS_LITERAL_STRING("invalid"), PR_FALSE, PR_TRUE);
  if (NS_FAILED(rv)) {
    return PR_FALSE;
  }
  nsCOMPtr<nsIDOMEventTarget> target = do_QueryInterface(aElement);
  if (!target) {
    return PR_FALSE;
  }
  PRBool defaultAction = PR_TRUE;
  rv = target->DispatchEvent(event, &defaultAction);
  if (aDefaultActionEnabled) {
    *aDefaultActionEnabled = defaultAction;
  }
  return NS_SUCCEEDED(rv) ? PR_TRUE : PR_FALSE;
}
