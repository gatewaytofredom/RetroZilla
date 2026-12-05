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
 * the RetroZilla project.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you do not wish to allow others to use your version of
 * this file only under the terms of the MPL, indicate your decision by
 * deleting the provisions above and replace them with the notice and other
 * provisions required by the GPL or the LGPL. If you do not delete any
 * provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#include "nsRZTokenList.h"
#include "nsIContent.h"
#include "nsINameSpaceManager.h"
#include "nsIAtom.h"
#include "nsTArray.h"
#include "nsString.h"
#include "nsDOMError.h"
#include "nsIDOMClassInfo.h"

NS_INTERFACE_MAP_BEGIN(nsRZTokenList)
  NS_INTERFACE_MAP_ENTRY(nsIDOMTokenList)
  NS_INTERFACE_MAP_ENTRY_AMBIGUOUS(nsISupports, nsIDOMTokenList)
  NS_INTERFACE_MAP_ENTRY_DOM_CLASSINFO(RZTokenList)
NS_INTERFACE_MAP_END

NS_IMPL_ADDREF(nsRZTokenList)
NS_IMPL_RELEASE(nsRZTokenList)

nsRZTokenList::nsRZTokenList(nsIContent* aElement)
  : mElement(aElement)
{
}

nsRZTokenList::~nsRZTokenList()
{
}

nsresult
nsRZTokenList::GetClassString(nsAString& aValue) const
{
  aValue.Truncate();
  if (!mElement) {
    return NS_OK;
  }
  nsCOMPtr<nsIAtom> classAtom = do_GetAtom(NS_LITERAL_STRING("class"));
  if (!classAtom) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  mElement->GetAttr(kNameSpaceID_None, classAtom, aValue);
  return NS_OK;
}

nsresult
nsRZTokenList::SetClassString(const nsAString& aValue)
{
  if (!mElement) {
    return NS_ERROR_NULL_POINTER;
  }
  nsCOMPtr<nsIAtom> classAtom = do_GetAtom(NS_LITERAL_STRING("class"));
  if (!classAtom) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  mElement->SetAttr(kNameSpaceID_None, classAtom, aValue, PR_TRUE);
  return NS_OK;
}


static PRBool
RZIsAsciiWhitespace(PRUnichar aChar)
{
  return aChar == PRUnichar(' ') || aChar == PRUnichar('\t') ||
         aChar == PRUnichar('\n') || aChar == PRUnichar('\r') ||
         aChar == PRUnichar('\f');
}

/* Split a class attribute value into tokens (ASCII whitespace separated). */
static void
RZSplitTokens(const nsAString& aValue, nsTArray<nsString>& aTokens)
{
  PRUint32 len = aValue.Length();
  const PRUnichar* buf = aValue.BeginReading();
  PRUint32 i = 0;
  while (i < len) {
    while (i < len && RZIsAsciiWhitespace(buf[i])) {
      ++i;
    }
    PRUint32 start = i;
    while (i < len && !RZIsAsciiWhitespace(buf[i])) {
      ++i;
    }
    if (i > start) {
      nsAutoString tok;
      tok.Append(buf + start, i - start);
      aTokens.AppendElement(tok);
    }
  }
}

static PRBool
RZTokenValid(const nsAString& aToken, nsresult* aError)
{
  if (aToken.IsEmpty()) {
    *aError = NS_ERROR_DOM_SYNTAX_ERR;
    return PR_FALSE;
  }
  PRUint32 len = aToken.Length();
  const PRUnichar* buf = aToken.BeginReading();
  for (PRUint32 i = 0; i < len; ++i) {
    if (RZIsAsciiWhitespace(buf[i])) {
      *aError = NS_ERROR_DOM_INVALID_CHARACTER_ERR;
      return PR_FALSE;
    }
  }
  return PR_TRUE;
}

NS_IMETHODIMP
nsRZTokenList::GetLength(PRUint32* aLength)
{
  NS_ENSURE_ARG_POINTER(aLength);
  nsAutoString value;
  nsresult rv = GetClassString(value);
  if (NS_FAILED(rv)) {
    return rv;
  }
  nsTArray<nsString> tokens;
  RZSplitTokens(value, tokens);
  *aLength = (PRUint32) tokens.Length();
  return NS_OK;
}

NS_IMETHODIMP
nsRZTokenList::Item(PRUint32 aIndex, nsAString& aReturn)
{
  aReturn.Truncate();
  nsAutoString value;
  nsresult rv = GetClassString(value);
  if (NS_FAILED(rv)) {
    return rv;
  }
  nsTArray<nsString> tokens;
  RZSplitTokens(value, tokens);
  if (aIndex < (PRUint32) tokens.Length()) {
    aReturn = tokens[aIndex];
  }
  return NS_OK;
}

NS_IMETHODIMP
nsRZTokenList::Contains(const nsAString& aToken, PRBool* aResult)
{
  NS_ENSURE_ARG_POINTER(aResult);
  *aResult = PR_FALSE;
  nsAutoString value;
  nsresult rv = GetClassString(value);
  if (NS_FAILED(rv)) {
    return rv;
  }
  nsTArray<nsString> tokens;
  RZSplitTokens(value, tokens);
  PRInt32 count = (PRInt32) tokens.Length();
  for (PRInt32 i = 0; i < count; ++i) {
    if (tokens[i].Equals(aToken)) {
      *aResult = PR_TRUE;
      return NS_OK;
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsRZTokenList::Add(const nsAString& aToken)
{
  nsresult error = NS_OK;
  if (!RZTokenValid(aToken, &error)) {
    return error;
  }
  PRBool has = PR_FALSE;
  nsresult rv = Contains(aToken, &has);
  if (NS_FAILED(rv)) {
    return rv;
  }
  if (has) {
    return NS_OK;
  }
  nsAutoString value;
  rv = GetClassString(value);
  if (NS_FAILED(rv)) {
    return rv;
  }
  if (!value.IsEmpty()) {
    value.Append(PRUnichar(' '));
  }
  value.Append(aToken);
  return SetClassString(value);
}

NS_IMETHODIMP
nsRZTokenList::Remove(const nsAString& aToken)
{
  nsresult error = NS_OK;
  if (!RZTokenValid(aToken, &error)) {
    return error;
  }
  nsAutoString value;
  nsresult rv = GetClassString(value);
  if (NS_FAILED(rv)) {
    return rv;
  }
  nsTArray<nsString> tokens;
  RZSplitTokens(value, tokens);
  PRInt32 count = (PRInt32) tokens.Length();
  nsAutoString newValue;
  PRBool removed = PR_FALSE;
  for (PRInt32 i = 0; i < count; ++i) {
    if (!removed && tokens[i].Equals(aToken)) {
      removed = PR_TRUE;
      continue;
    }
    if (!newValue.IsEmpty()) {
      newValue.Append(PRUnichar(' '));
    }
    newValue.Append(tokens[i]);
  }
  if (removed) {
    return SetClassString(newValue);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsRZTokenList::Toggle(const nsAString& aToken, PRBool* aResult)
{
  NS_ENSURE_ARG_POINTER(aResult);
  nsresult error = NS_OK;
  if (!RZTokenValid(aToken, &error)) {
    return error;
  }
  PRBool has = PR_FALSE;
  nsresult rv = Contains(aToken, &has);
  if (NS_FAILED(rv)) {
    return rv;
  }
  if (has) {
    rv = Remove(aToken);
    if (NS_FAILED(rv)) {
      return rv;
    }
    *aResult = PR_FALSE;
  } else {
    rv = Add(aToken);
    if (NS_FAILED(rv)) {
      return rv;
    }
    *aResult = PR_TRUE;
  }
  return NS_OK;
}
