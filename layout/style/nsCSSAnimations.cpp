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

#include "nsCSSAnimations.h"
#include "nsCSSDeclaration.h"
#include "nsICSSStyleSheet.h"
#include "nsICSSGroupRule.h"
#include "nsICSSLoader.h"
#include "nsICSSParser.h"
#include "nsIDOMCSSStyleSheet.h"
#include "nsIDocument.h"
#include "nsIStyleSheet.h"
#include "nsIURI.h"
#include "nsCOMPtr.h"
#include "nsContentUtils.h"
#include "nsDOMError.h"
#include "nsNetUtil.h"
#include "nsICSSOMFactory.h"
#include "nsIUnicharInputStream.h"
#include "nsStringStream.h"

class CSSKeyframesRuleListImpl : public nsIDOMCSSRuleList
{
public:
  CSSKeyframesRuleListImpl(nsCSSKeyframesRule* aRule)
    : mRule(aRule) {}

  NS_DECL_ISUPPORTS
  NS_DECL_NSIDOMCSSRULELIST

  void DropReference() { mRule = nsnull; }

protected:
  virtual ~CSSKeyframesRuleListImpl() {}

private:
  nsCSSKeyframesRule* mRule;
};

NS_IMPL_ADDREF(CSSKeyframesRuleListImpl)
NS_IMPL_RELEASE(CSSKeyframesRuleListImpl)

NS_INTERFACE_MAP_BEGIN(CSSKeyframesRuleListImpl)
  NS_INTERFACE_MAP_ENTRY(nsIDOMCSSRuleList)
  NS_INTERFACE_MAP_ENTRY(nsISupports)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(CSSRuleList)
NS_INTERFACE_MAP_END

NS_IMETHODIMP
CSSKeyframesRuleListImpl::GetLength(PRUint32* aLength)
{
  *aLength = mRule ? PRUint32(mRule->KeyframeCount()) : 0;
  return NS_OK;
}

NS_IMETHODIMP
CSSKeyframesRuleListImpl::Item(PRUint32 aIndex, nsIDOMCSSRule** aReturn)
{
  *aReturn = nsnull;
  if (!mRule || aIndex >= PRUint32(mRule->KeyframeCount())) {
    return NS_OK;
  }
  nsCSSKeyframeRule* kf = mRule->KeyframeAt(PRInt32(aIndex));
  if (!kf) {
    return NS_OK;
  }
  return kf->GetDOMRule(aReturn);
}

// ---------------------------------------------------------------------------
// nsRZKeyframeDOMDeclaration
// ---------------------------------------------------------------------------

nsRZKeyframeDOMDeclaration::nsRZKeyframeDOMDeclaration(nsCSSKeyframeRule* aRule)
  : mRule(aRule)
{
}

nsRZKeyframeDOMDeclaration::~nsRZKeyframeDOMDeclaration()
{
}

NS_IMPL_ADDREF(nsRZKeyframeDOMDeclaration)
NS_IMPL_RELEASE(nsRZKeyframeDOMDeclaration)

NS_INTERFACE_MAP_BEGIN(nsRZKeyframeDOMDeclaration)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(CSSStyleDeclaration)
NS_INTERFACE_MAP_END_INHERITING(nsDOMCSSDeclaration)

void
nsRZKeyframeDOMDeclaration::DropReference(void)
{
  mRule = nsnull;
}

NS_IMETHODIMP
nsRZKeyframeDOMDeclaration::GetParentRule(nsIDOMCSSRule** aParent)
{
  *aParent = nsnull;
  if (mRule) {
    return mRule->GetDOMRule(aParent);
  }
  return NS_OK;
}

nsresult
nsRZKeyframeDOMDeclaration::GetCSSDeclaration(nsCSSDeclaration** aDecl,
                                              PRBool aAllocate)
{
  *aDecl = nsnull;
  if (!mRule) {
    return NS_ERROR_FAILURE;
  }
  if (!mRule->Declaration() && aAllocate) {
    nsCSSDeclaration* decl = new nsCSSDeclaration();
    if (!decl) {
      return NS_ERROR_OUT_OF_MEMORY;
    }
    mRule->SetDeclaration(decl);
  }
  *aDecl = mRule->Declaration();
  return NS_OK;
}

nsresult
nsRZKeyframeDOMDeclaration::GetCSSParsingEnvironment(nsIURI** aSheetURI,
                                                     nsIURI** aBaseURI,
                                                     nsICSSLoader** aCSSLoader,
                                                     nsICSSParser** aCSSParser)
{
  *aSheetURI = nsnull;
  *aBaseURI = nsnull;
  *aCSSLoader = nsnull;
  *aCSSParser = nsnull;
  if (!mRule) {
    return NS_ERROR_FAILURE;
  }
  nsCOMPtr<nsIStyleSheet> sheet;
  mRule->GetStyleSheet(*getter_AddRefs(sheet));
  if (sheet) {
    sheet->GetSheetURI(aSheetURI);
    sheet->GetBaseURI(aBaseURI);
    nsCOMPtr<nsIDocument> doc;
    sheet->GetOwningDocument(*getter_AddRefs(doc));
    if (doc) {
      NS_ADDREF(*aCSSLoader = doc->CSSLoader());
    }
  }
  nsresult rv = NS_OK;
  if (*aCSSLoader) {
    nsCOMPtr<nsICSSStyleSheet> cssSheet = do_QueryInterface(sheet);
    rv = (*aCSSLoader)->GetParserFor(cssSheet, aCSSParser);
  } else {
    rv = NS_NewCSSParser(aCSSParser);
  }
  return rv;
}

nsresult
nsRZKeyframeDOMDeclaration::DeclarationChanged()
{
  return NS_OK;
}

// ---------------------------------------------------------------------------
// nsCSSKeyframeRule
// ---------------------------------------------------------------------------

nsCSSKeyframeRule::nsCSSKeyframeRule(const nsAString& aKeyText,
                                     nsCSSDeclaration* aDecl)
  : mKeyText(aKeyText),
    mDeclaration(aDecl),
    mDOMDeclaration(nsnull)
{
  if (mDeclaration) {
    mDeclaration->AddRef();
  }
}

nsCSSKeyframeRule::nsCSSKeyframeRule(const nsCSSKeyframeRule& aCopy)
  : nsCSSRule(aCopy),
    mKeyText(aCopy.mKeyText),
    mDeclaration(nsnull),
    mDOMDeclaration(nsnull)
{
  if (aCopy.mDeclaration) {
    mDeclaration = new nsCSSDeclaration(*aCopy.mDeclaration);
    if (mDeclaration) {
      mDeclaration->AddRef();
    }
  }
}

nsCSSKeyframeRule::~nsCSSKeyframeRule()
{
  if (mDOMDeclaration) {
    mDOMDeclaration->DropReference();
    NS_RELEASE(mDOMDeclaration);
  }
  if (mDeclaration) {
    mDeclaration->Release();
    mDeclaration = nsnull;
  }
}

NS_IMPL_ADDREF_INHERITED(nsCSSKeyframeRule, nsCSSRule)
NS_IMPL_RELEASE_INHERITED(nsCSSKeyframeRule, nsCSSRule)

NS_INTERFACE_MAP_BEGIN(nsCSSKeyframeRule)
  NS_INTERFACE_MAP_ENTRY(nsICSSRule)
  NS_INTERFACE_MAP_ENTRY(nsIStyleRule)
  NS_INTERFACE_MAP_ENTRY(nsIDOMCSSRule)
  NS_INTERFACE_MAP_ENTRY(nsIDOMCSSKeyframeRule)
  NS_INTERFACE_MAP_ENTRY_AMBIGUOUS(nsISupports, nsICSSRule)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(CSSKeyframeRule)
NS_INTERFACE_MAP_END

NS_IMETHODIMP
nsCSSKeyframeRule::MapRuleInfoInto(nsRuleData* aRuleData)
{
  return NS_OK;
}

#ifdef DEBUG
NS_IMETHODIMP
nsCSSKeyframeRule::List(FILE* out, PRInt32 aIndent) const
{
  for (PRInt32 i = aIndent; --i >= 0; ) fputs("  ", out);
  fprintf(out, "@keyframe %s\n", NS_ConvertUTF16toUTF8(mKeyText).get());
  return NS_OK;
}
#endif

NS_IMETHODIMP
nsCSSKeyframeRule::GetType(PRInt32& aType) const
{
  aType = nsICSSRule::KEYFRAME_RULE;
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetStyleSheet(nsIStyleSheet*& aSheet) const
{
  return nsCSSRule::GetStyleSheet(aSheet);
}

NS_IMETHODIMP
nsCSSKeyframeRule::SetStyleSheet(nsICSSStyleSheet* aSheet)
{
  return nsCSSRule::SetStyleSheet(aSheet);
}

NS_IMETHODIMP
nsCSSKeyframeRule::SetParentRule(nsICSSGroupRule* aRule)
{
  return nsCSSRule::SetParentRule(aRule);
}

NS_IMETHODIMP
nsCSSKeyframeRule::Clone(nsICSSRule*& aClone) const
{
  nsCSSKeyframeRule* clone = new nsCSSKeyframeRule(*this);
  if (!clone) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  NS_ADDREF(aClone = clone);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetDOMRule(nsIDOMCSSRule** aDOMRule)
{
  *aDOMRule = this;
  NS_ADDREF(*aDOMRule);
  return NS_OK;
}

void
nsCSSKeyframeRule::SetDeclaration(nsCSSDeclaration* aDecl)
{
  if (mDeclaration) {
    mDeclaration->Release();
  }
  mDeclaration = aDecl;
  if (mDeclaration) {
    mDeclaration->AddRef();
  }
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetType(PRUint16* aType)
{
  *aType = nsIDOMCSSRule::KEYFRAME_RULE;
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetCssText(nsAString& aCssText)
{
  aCssText.Assign(mKeyText);
  aCssText.AppendLiteral(" { ");
  if (mDeclaration) {
    nsAutoString declStr;
    mDeclaration->ToString(declStr);
    aCssText.Append(declStr);
  }
  aCssText.AppendLiteral(" }");
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::SetCssText(const nsAString& aCssText)
{
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetParentStyleSheet(nsIDOMCSSStyleSheet** aSheet)
{
  *aSheet = nsnull;
  if (mSheet) {
    return CallQueryInterface(mSheet, aSheet);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetParentRule(nsIDOMCSSRule** aParentRule)
{
  *aParentRule = nsnull;
  if (mParentRule) {
    return mParentRule->GetDOMRule(aParentRule);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetKeyText(nsAString& aKeyText)
{
  aKeyText.Assign(mKeyText);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::SetKeyText(const nsAString& aKeyText)
{
  mKeyText.Assign(aKeyText);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframeRule::GetStyle(nsIDOMCSSStyleDeclaration** aStyle)
{
  if (!mDOMDeclaration) {
    mDOMDeclaration = new nsRZKeyframeDOMDeclaration(this);
    if (!mDOMDeclaration) {
      return NS_ERROR_OUT_OF_MEMORY;
    }
    NS_ADDREF(mDOMDeclaration);
  }
  NS_ADDREF(*aStyle = mDOMDeclaration);
  return NS_OK;
}

// ---------------------------------------------------------------------------
// nsCSSKeyframesRule
// ---------------------------------------------------------------------------

nsCSSKeyframesRule::nsCSSKeyframesRule(const nsAString& aName)
  : mName(aName),
    mRuleCollection(nsnull)
{
}

nsCSSKeyframesRule::nsCSSKeyframesRule(const nsCSSKeyframesRule& aCopy)
  : nsCSSRule(aCopy),
    mName(aCopy.mName),
    mRuleCollection(nsnull)
{
  PRInt32 count = aCopy.mRules.Count();
  for (PRInt32 i = 0; i < count; i++) {
    nsCSSKeyframeRule* orig =
      NS_STATIC_CAST(nsCSSKeyframeRule*, aCopy.mRules.ElementAt(i));
    if (orig) {
      nsCSSKeyframeRule* copy = new nsCSSKeyframeRule(*orig);
      if (copy) {
        AppendKeyframeRule(copy);
      }
    }
  }
}

nsCSSKeyframesRule::~nsCSSKeyframesRule()
{
  if (mRuleCollection) {
    NS_STATIC_CAST(CSSKeyframesRuleListImpl*, mRuleCollection)->DropReference();
    NS_RELEASE(mRuleCollection);
  }
  PRInt32 count = mRules.Count();
  for (PRInt32 i = 0; i < count; i++) {
    nsCSSKeyframeRule* kf =
      NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(i));
    NS_IF_RELEASE(kf);
  }
  mRules.Clear();
}

NS_IMPL_ADDREF_INHERITED(nsCSSKeyframesRule, nsCSSRule)
NS_IMPL_RELEASE_INHERITED(nsCSSKeyframesRule, nsCSSRule)

NS_INTERFACE_MAP_BEGIN(nsCSSKeyframesRule)
  NS_INTERFACE_MAP_ENTRY(nsICSSRule)
  NS_INTERFACE_MAP_ENTRY(nsIStyleRule)
  NS_INTERFACE_MAP_ENTRY(nsIDOMCSSRule)
  NS_INTERFACE_MAP_ENTRY(nsIDOMCSSKeyframesRule)
  NS_INTERFACE_MAP_ENTRY_AMBIGUOUS(nsISupports, nsICSSRule)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(CSSKeyframesRule)
NS_INTERFACE_MAP_END

NS_IMETHODIMP
nsCSSKeyframesRule::MapRuleInfoInto(nsRuleData* aRuleData)
{
  return NS_OK;
}

#ifdef DEBUG
NS_IMETHODIMP
nsCSSKeyframesRule::List(FILE* out, PRInt32 aIndent) const
{
  for (PRInt32 i = aIndent; --i >= 0; ) fputs("  ", out);
  fprintf(out, "@keyframes %s (%d rules)\n",
          NS_ConvertUTF16toUTF8(mName).get(), mRules.Count());
  return NS_OK;
}
#endif

NS_IMETHODIMP
nsCSSKeyframesRule::GetType(PRInt32& aType) const
{
  aType = nsICSSRule::KEYFRAMES_RULE;
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetStyleSheet(nsIStyleSheet*& aSheet) const
{
  return nsCSSRule::GetStyleSheet(aSheet);
}

NS_IMETHODIMP
nsCSSKeyframesRule::SetStyleSheet(nsICSSStyleSheet* aSheet)
{
  PRInt32 count = mRules.Count();
  for (PRInt32 i = 0; i < count; i++) {
    nsCSSKeyframeRule* kf =
      NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(i));
    if (kf) {
      kf->SetStyleSheet(aSheet);
    }
  }
  return nsCSSRule::SetStyleSheet(aSheet);
}

NS_IMETHODIMP
nsCSSKeyframesRule::SetParentRule(nsICSSGroupRule* aRule)
{
  return nsCSSRule::SetParentRule(aRule);
}

NS_IMETHODIMP
nsCSSKeyframesRule::Clone(nsICSSRule*& aClone) const
{
  nsCSSKeyframesRule* clone = new nsCSSKeyframesRule(*this);
  if (!clone) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  NS_ADDREF(aClone = clone);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetDOMRule(nsIDOMCSSRule** aDOMRule)
{
  *aDOMRule = this;
  NS_ADDREF(*aDOMRule);
  return NS_OK;
}

void
nsCSSKeyframesRule::AppendKeyframeRule(nsCSSKeyframeRule* aRule)
{
  if (!aRule) {
    return;
  }
  NS_ADDREF(aRule);
  aRule->SetStyleSheet(mSheet);
  mRules.AppendElement(aRule);
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetType(PRUint16* aType)
{
  *aType = nsIDOMCSSRule::KEYFRAMES_RULE;
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetCssText(nsAString& aCssText)
{
  aCssText.AssignLiteral("@keyframes ");
  aCssText.Append(mName);
  aCssText.AppendLiteral(" { ");
  PRInt32 count = mRules.Count();
  for (PRInt32 i = 0; i < count; i++) {
    nsCSSKeyframeRule* kf =
      NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(i));
    if (kf) {
      nsAutoString subText;
      kf->GetCssText(subText);
      aCssText.Append(subText);
      aCssText.Append(PRUnichar(' '));
    }
  }
  aCssText.Append(PRUnichar('}'));
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::SetCssText(const nsAString& aCssText)
{
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetParentStyleSheet(nsIDOMCSSStyleSheet** aSheet)
{
  *aSheet = nsnull;
  if (mSheet) {
    return CallQueryInterface(mSheet, aSheet);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetParentRule(nsIDOMCSSRule** aParentRule)
{
  *aParentRule = nsnull;
  if (mParentRule) {
    return mParentRule->GetDOMRule(aParentRule);
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetName(nsAString& aName)
{
  aName.Assign(mName);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::SetName(const nsAString& aName)
{
  mName.Assign(aName);
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::GetCssRules(nsIDOMCSSRuleList** aRuleList)
{
  if (!mRuleCollection) {
    mRuleCollection = new CSSKeyframesRuleListImpl(this);
    if (!mRuleCollection) {
      return NS_ERROR_OUT_OF_MEMORY;
    }
    NS_ADDREF(mRuleCollection);
  }
  NS_ADDREF(*aRuleList = mRuleCollection);
  return NS_OK;
}

static void
RZNormalizeKeyframeKey(const nsAString& aIn, nsAString& aOut)
{
  nsAutoString tmp(aIn);
  tmp.CompressWhitespace(PR_TRUE, PR_TRUE);
  if (tmp.LowerCaseEqualsLiteral("from")) {
    aOut.AssignLiteral("0%");
  } else if (tmp.LowerCaseEqualsLiteral("to")) {
    aOut.AssignLiteral("100%");
  } else {
    aOut.Assign(tmp);
  }
}

NS_IMETHODIMP
nsCSSKeyframesRule::AppendRule(const nsAString& aRule)
{
  nsAutoString wrapped;
  wrapped.AssignLiteral("@keyframes _ { ");
  wrapped.Append(aRule);
  wrapped.AppendLiteral(" }");

  nsCOMPtr<nsICSSParser> parser;
  nsresult rv = NS_NewCSSParser(getter_AddRefs(parser));
  if (NS_FAILED(rv) || !parser) {
    return rv;
  }
  nsCOMPtr<nsIURI> dummyURI;
  NS_NewURI(getter_AddRefs(dummyURI), NS_LITERAL_CSTRING("about:blank"));
  nsRefPtr<nsICSSStyleSheet> dummySheet;
  NS_NewCSSStyleSheet(getter_AddRefs(dummySheet));
  if (!dummySheet) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  nsCOMPtr<nsIUnicharInputStream> input;
  rv = NS_NewStringUnicharInputStream(getter_AddRefs(input), &wrapped, PR_FALSE);
  if (NS_FAILED(rv) || !input) {
    return rv;
  }
  nsICSSStyleSheet* rawSheet = nsnull;
  rv = parser->Parse(input, dummyURI, dummyURI, 0, rawSheet);
  nsCOMPtr<nsICSSStyleSheet> parsedSheet = dont_AddRef(rawSheet);
  if (NS_FAILED(rv) || !parsedSheet) {
    return rv;
  }
  PRInt32 count = 0;
  parsedSheet->StyleRuleCount(count);
  if (count > 0) {
    nsCOMPtr<nsICSSRule> parsedRule;
    parsedSheet->GetStyleRuleAt(0, *getter_AddRefs(parsedRule));
    if (parsedRule) {
      PRInt32 rtype = 0;
      parsedRule->GetType(rtype);
      if (rtype == nsICSSRule::KEYFRAMES_RULE) {
        nsCSSKeyframesRule* kfs =
          NS_STATIC_CAST(nsCSSKeyframesRule*,
                         NS_STATIC_CAST(nsICSSRule*, parsedRule.get()));
        PRInt32 kfCount = kfs->KeyframeCount();
        for (PRInt32 i = 0; i < kfCount; i++) {
          nsCSSKeyframeRule* kf = kfs->KeyframeAt(i);
          if (kf) {
            nsCSSKeyframeRule* copy = new nsCSSKeyframeRule(*kf);
            if (copy) {
              AppendKeyframeRule(copy);
            }
          }
        }
      }
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::DeleteRule(const nsAString& aKey)
{
  nsAutoString target;
  RZNormalizeKeyframeKey(aKey, target);
  for (PRInt32 i = mRules.Count() - 1; i >= 0; i--) {
    nsCSSKeyframeRule* kf =
      NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(i));
    if (kf) {
      nsAutoString norm;
      RZNormalizeKeyframeKey(kf->KeyText(), norm);
      if (norm.Equals(target) || kf->KeyText().Equals(aKey)) {
        mRules.RemoveElementAt(i);
        NS_RELEASE(kf);
        return NS_OK;
      }
    }
  }
  return NS_OK;
}

NS_IMETHODIMP
nsCSSKeyframesRule::FindRule(const nsAString& aKey,
                             nsIDOMCSSKeyframeRule** _retval)
{
  *_retval = nsnull;
  nsAutoString target;
  RZNormalizeKeyframeKey(aKey, target);
  for (PRInt32 i = mRules.Count() - 1; i >= 0; i--) {
    nsCSSKeyframeRule* kf =
      NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(i));
    if (kf) {
      nsAutoString norm;
      RZNormalizeKeyframeKey(kf->KeyText(), norm);
      if (norm.Equals(target) || kf->KeyText().Equals(aKey)) {
        NS_ADDREF(*_retval = kf);
        return NS_OK;
      }
    }
  }
  return NS_OK;
}
