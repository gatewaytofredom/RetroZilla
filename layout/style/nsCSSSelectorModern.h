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
 * The Original Code is RetroZilla CSS selector modernization code.
 *
 * The Initial Developer of the Original Code is
 * RetroZilla Contributors.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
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

#ifndef nsCSSSelectorModern_h___
#define nsCSSSelectorModern_h___

#include "nscore.h"

class nsIAtom;
class nsIContent;
class nsPresContext;
class nsVoidArray;
struct nsCSSSelector;
struct nsCSSSelectorList;
struct RuleProcessorData;

/* Returns PR_TRUE when layout.css.has-selector.enabled is true (default). */
PRBool RZIsHasSelectorEnabled();

/* Returns PR_TRUE when layout.css.modern-pseudos.enabled is true (default). */
PRBool RZIsModernPseudosEnabled();

/* Returns PR_TRUE if aAtom is one of the modern pseudo-classes gated by
   layout.css.modern-pseudos.enabled. */
PRBool RZIsModernPseudoClass(nsIAtom* aAtom);

/* Defined in nsCSSStyleSheet.cpp: match a single compound selector or a
   right-to-left selector chain starting at aSelector. */
PRBool RZSelectorMatchesSingle(RuleProcessorData& aData,
                               nsCSSSelector* aSelector,
                               PRInt32 aStateMask,
                               nsIAtom* aAttribute);

PRBool RZSelectorMatchesChain(RuleProcessorData& aData,
                              nsCSSSelector* aSelector,
                              PRInt32 aStateMask,
                              nsIAtom* aAttribute);

/* Match a :has() relative selector list against aAnchor. */
PRBool RZHasSelectorMatches(nsPresContext* aPresContext,
                            nsIContent* aAnchor,
                            nsCSSSelectorList* aHasList);

/* Check whether a state or attribute change on aContent may affect any
   :has() selector in aHasSelectors, scheduling a bounded restyle if so. */
void RZCheckHasInvalidation(nsPresContext* aPresContext,
                            nsIContent* aContent,
                            PRInt32 aStateMask,
                            nsIAtom* aAttribute,
                            const nsVoidArray& aHasSelectors);

#endif /* nsCSSSelectorModern_h___ */
