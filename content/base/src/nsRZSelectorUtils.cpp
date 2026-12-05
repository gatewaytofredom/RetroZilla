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

#include "nsRZSelectorUtils.h"
#include "nsRZNodeList.h"
#include "nsIDOMDocument.h"
#include "nsIDocument.h"
#include "nsIPresShell.h"
#include "nsPresContext.h"
#include "nsIContent.h"
#include "nsCOMArray.h"

/* Get the pres context and HTML-ness for the document owning aNode. */
static nsPresContext*
RZGetPresContextAndHTML(nsIDOMNode* aNode, PRBool* aIsHTML)
{
  *aIsHTML = PR_FALSE;
  if (!aNode) {
    return nsnull;
  }
  PRUint16 nodeType = 0;
  aNode->GetNodeType(&nodeType);
  nsCOMPtr<nsIDOMDocument> domDoc;
  if (nodeType == nsIDOMNode::DOCUMENT_NODE) {
    domDoc = do_QueryInterface(aNode);
  } else {
    aNode->GetOwnerDocument(getter_AddRefs(domDoc));
  }
  if (!domDoc) {
    return nsnull;
  }
  nsCOMPtr<nsIDOMElement> root;
  domDoc->GetDocumentElement(getter_AddRefs(root));
  if (root) {
    nsCOMPtr<nsIContent> rootContent = do_QueryInterface(root);
    if (rootContent) {
      *aIsHTML = rootContent->IsContentOfType(nsIContent::eHTML);
    }
  }
  nsCOMPtr<nsIDocument> doc = do_QueryInterface(domDoc);
  if (!doc) {
    return nsnull;
  }
  nsIPresShell* shell = doc->GetShellAt(0);
  return shell ? shell->GetPresContext() : nsnull;
}

/* Pre-order walk collecting elements that match the selector list. */
static void
RZCollectMatches(nsIDOMNode* aNode, nsPresContext* aPresContext,
                 void* aSelectorList, nsCOMArray<nsIDOMNode>& aResults)
{
  nsCOMPtr<nsIDOMNode> child;
  aNode->GetFirstChild(getter_AddRefs(child));
  while (child.get()) {
    nsCOMPtr<nsIDOMNode> next;
    child->GetNextSibling(getter_AddRefs(next));
    PRUint16 type = 0;
    child->GetNodeType(&type);
    if (type == nsIDOMNode::ELEMENT_NODE) {
      nsCOMPtr<nsIContent> content = do_QueryInterface(child);
      if (content.get() &&
          RZSelectorListMatches(aPresContext, content, aSelectorList)) {
        aResults.AppendObject(child);
      }
      RZCollectMatches(child, aPresContext, aSelectorList, aResults);
    }
    child = next;
  }
}

nsresult
RZQuerySelectorAll(nsIDOMNode* aRoot, const nsAString& aSelector,
                   nsIDOMNodeList** aResult)
{
  NS_ENSURE_ARG_POINTER(aResult);
  *aResult = nsnull;
  if (!aRoot) {
    return NS_ERROR_NULL_POINTER;
  }

  PRBool isHTML = PR_FALSE;
  nsPresContext* presContext = RZGetPresContextAndHTML(aRoot, &isHTML);

  PRBool quirkMode = PR_FALSE;
  if (presContext) {
    quirkMode =
      presContext->CompatibilityMode() == eCompatibility_NavQuirks;
  }

  void* selectorList = nsnull;
  nsresult rv = RZParseSelectorString(aSelector, !isHTML, quirkMode,
                                      &selectorList);
  if (NS_FAILED(rv)) {
    return rv;
  }

  nsCOMArray<nsIDOMNode> results;
  if (presContext) {
    RZCollectMatches(aRoot, presContext, selectorList, results);
  }
  RZFreeSelectorList(selectorList);

  nsRZNodeList* nodeList = new nsRZNodeList();
  if (!nodeList) {
    return NS_ERROR_OUT_OF_MEMORY;
  }
  PRInt32 count = results.Count();
  for (PRInt32 i = 0; i < count; ++i) {
    nodeList->AppendNode(results.ObjectAt(i));
  }
  NS_ADDREF(*aResult = nodeList);
  return NS_OK;
}

nsresult
RZQuerySelector(nsIDOMNode* aRoot, const nsAString& aSelector,
                nsIDOMElement** aResult)
{
  NS_ENSURE_ARG_POINTER(aResult);
  *aResult = nsnull;

  nsCOMPtr<nsIDOMNodeList> list;
  nsresult rv = RZQuerySelectorAll(aRoot, aSelector, getter_AddRefs(list));
  if (NS_FAILED(rv)) {
    return rv;
  }
  if (list) {
    PRUint32 length = 0;
    list->GetLength(&length);
    if (length > 0) {
      nsCOMPtr<nsIDOMNode> node;
      list->Item(0, getter_AddRefs(node));
      if (node) {
        nsCOMPtr<nsIDOMElement> element = do_QueryInterface(node);
        if (element) {
          NS_ADDREF(*aResult = element);
        }
      }
    }
  }
  return NS_OK;
}
