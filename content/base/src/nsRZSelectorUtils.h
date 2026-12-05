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

#ifndef nsRZSelectorUtils_h__
#define nsRZSelectorUtils_h__

#include "nsString.h"
#include "nsIDOMNode.h"
#include "nsIDOMElement.h"
#include "nsIDOMNodeList.h"

class nsIContent;
class nsPresContext;

/* Helpers implemented in layout/style (gklayout) for querySelector. */
nsresult RZParseSelectorString(const nsAString& aSelector,
                               PRBool aCaseSensitive, PRBool aQuirkMode,
                               void** aSelectorList);
PRBool RZSelectorListMatches(nsPresContext* aPresContext, nsIContent* aContent,
                             void* aSelectorList);
void RZFreeSelectorList(void* aSelectorList);

/* querySelector / querySelectorAll over the subtree rooted at aRoot
   (the root itself is not tested, matching the DOM spec). */
nsresult RZQuerySelector(nsIDOMNode* aRoot, const nsAString& aSelector,
                         nsIDOMElement** aResult);
nsresult RZQuerySelectorAll(nsIDOMNode* aRoot, const nsAString& aSelector,
                            nsIDOMNodeList** aResult);

#endif // nsRZSelectorUtils_h__
