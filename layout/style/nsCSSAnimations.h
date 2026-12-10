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

#ifndef nsCSSAnimations_h_
#define nsCSSAnimations_h_

#include "nsCSSRule.h"
#include "nsICSSRule.h"
#include "nsIDOMCSSKeyframeRule.h"
#include "nsIDOMCSSKeyframesRule.h"
#include "nsIDOMCSSRuleList.h"
#include "nsDOMCSSDeclaration.h"
#include "nsVoidArray.h"
#include "nsString.h"

class nsCSSDeclaration;
class nsCSSKeyframeRule;
class nsCSSKeyframesRule;

class nsRZKeyframeDOMDeclaration : public nsDOMCSSDeclaration
{
public:
  nsRZKeyframeDOMDeclaration(nsCSSKeyframeRule* aRule);
  virtual ~nsRZKeyframeDOMDeclaration();

  NS_DECL_ISUPPORTS

  NS_IMETHOD GetParentRule(nsIDOMCSSRule** aParent);
  virtual void DropReference(void);
  virtual nsresult GetCSSDeclaration(nsCSSDeclaration** aDecl,
                                     PRBool aAllocate);
  virtual nsresult GetCSSParsingEnvironment(nsIURI** aSheetURI,
                                            nsIURI** aBaseURI,
                                            nsICSSLoader** aCSSLoader,
                                            nsICSSParser** aCSSParser);
  virtual nsresult DeclarationChanged();

private:
  nsCSSKeyframeRule* mRule;
};

class nsCSSKeyframeRule : public nsCSSRule,
                          public nsICSSRule,
                          public nsIDOMCSSKeyframeRule
{
public:
  nsCSSKeyframeRule(const nsAString& aKeyText, nsCSSDeclaration* aDecl);
  nsCSSKeyframeRule(const nsCSSKeyframeRule& aCopy);
  virtual ~nsCSSKeyframeRule();

  NS_DECL_ISUPPORTS_INHERITED

  // nsIStyleRule
  NS_IMETHOD MapRuleInfoInto(nsRuleData* aRuleData);
#ifdef DEBUG
  NS_IMETHOD List(FILE* out = stdout, PRInt32 aIndent = 0) const;
#endif

  // nsICSSRule
  NS_IMETHOD GetType(PRInt32& aType) const;
  NS_IMETHOD GetStyleSheet(nsIStyleSheet*& aSheet) const;
  NS_IMETHOD SetStyleSheet(nsICSSStyleSheet* aSheet);
  NS_IMETHOD SetParentRule(nsICSSGroupRule* aRule);
  NS_IMETHOD Clone(nsICSSRule*& aClone) const;
  NS_IMETHOD GetDOMRule(nsIDOMCSSRule** aDOMRule);

  // nsIDOMCSSRule + nsIDOMCSSKeyframeRule
  NS_DECL_NSIDOMCSSRULE
  NS_DECL_NSIDOMCSSKEYFRAMERULE

  nsCSSDeclaration* Declaration() const { return mDeclaration; }
  void SetDeclaration(nsCSSDeclaration* aDecl);
  const nsAString& KeyText() const { return mKeyText; }
  nsICSSStyleSheet* GetSheetRaw() const { return mSheet; }

private:
  nsString mKeyText;
  nsCSSDeclaration* mDeclaration;
  nsRZKeyframeDOMDeclaration* mDOMDeclaration;
};

class nsCSSKeyframesRule : public nsCSSRule,
                           public nsICSSRule,
                           public nsIDOMCSSKeyframesRule
{
public:
  nsCSSKeyframesRule(const nsAString& aName);
  nsCSSKeyframesRule(const nsCSSKeyframesRule& aCopy);
  virtual ~nsCSSKeyframesRule();

  NS_DECL_ISUPPORTS_INHERITED

  // nsIStyleRule
  NS_IMETHOD MapRuleInfoInto(nsRuleData* aRuleData);
#ifdef DEBUG
  NS_IMETHOD List(FILE* out = stdout, PRInt32 aIndent = 0) const;
#endif

  // nsICSSRule
  NS_IMETHOD GetType(PRInt32& aType) const;
  NS_IMETHOD GetStyleSheet(nsIStyleSheet*& aSheet) const;
  NS_IMETHOD SetStyleSheet(nsICSSStyleSheet* aSheet);
  NS_IMETHOD SetParentRule(nsICSSGroupRule* aRule);
  NS_IMETHOD Clone(nsICSSRule*& aClone) const;
  NS_IMETHOD GetDOMRule(nsIDOMCSSRule** aDOMRule);

  // nsIDOMCSSRule + nsIDOMCSSKeyframesRule
  NS_DECL_NSIDOMCSSRULE
  NS_DECL_NSIDOMCSSKEYFRAMESRULE

  void AppendKeyframeRule(nsCSSKeyframeRule* aRule);
  PRInt32 KeyframeCount() const { return mRules.Count(); }
  nsCSSKeyframeRule* KeyframeAt(PRInt32 aIndex) const {
    return NS_STATIC_CAST(nsCSSKeyframeRule*, mRules.ElementAt(aIndex));
  }
  const nsAString& Name() const { return mName; }

private:
  nsString mName;
  nsVoidArray mRules;
  nsIDOMCSSRuleList* mRuleCollection;
};

#endif /* nsCSSAnimations_h_ */
