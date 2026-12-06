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

/* RetroZilla (card 149): HTML5 <template> element owning an inert
   DocumentFragment exposed via HTMLTemplateElement.content. */

#include "nsIDOMHTMLElement.h"
#include "nsIDOMDocumentFragment.h"
#include "nsIDOMNode.h"
#include "nsIDOMRange.h"
#include "nsIDOMNSRange.h"
#include "nsIDocument.h"
#include "nsIDocumentEncoder.h"
#include "nsIScriptLoader.h"
#include "nsGenericHTMLElement.h"
#include "nsRange.h"
#include "nsINodeInfo.h"
#include "nsNodeInfoManager.h"
#include "nsComponentManagerUtils.h"
#include "nsReadableUtils.h"

class nsHTMLTemplateElement : public nsGenericHTMLElement,
                              public nsIDOMHTMLElement,
                              public nsIRZHTMLTemplateElement
{
public:
  nsHTMLTemplateElement(nsINodeInfo *aNodeInfo);
  virtual ~nsHTMLTemplateElement();

  // nsISupports
  NS_DECL_ISUPPORTS_INHERITED

  // nsIDOMNode
  NS_FORWARD_NSIDOMNODE_NO_CLONENODE(nsGenericHTMLElement::)

  // nsIDOMElement
  NS_FORWARD_NSIDOMELEMENT(nsGenericHTMLElement::)

  // nsIDOMHTMLElement
  NS_FORWARD_NSIDOMHTMLELEMENT(nsGenericHTMLElement::)

  // nsIRZHTMLTemplateElement
  virtual nsIDOMDocumentFragment* GetContentFragment();

  virtual nsresult GetInnerHTML(nsAString& aInnerHTML);
  virtual nsresult SetInnerHTML(const nsAString& aInnerHTML);

protected:
  nsCOMPtr<nsIDOMDocumentFragment> mContent;
};


NS_IMPL_NS_NEW_HTML_ELEMENT(Template)


nsHTMLTemplateElement::nsHTMLTemplateElement(nsINodeInfo *aNodeInfo)
  : nsGenericHTMLElement(aNodeInfo)
{
}

nsHTMLTemplateElement::~nsHTMLTemplateElement()
{
}


NS_IMPL_ADDREF_INHERITED(nsHTMLTemplateElement, nsGenericElement)
NS_IMPL_RELEASE_INHERITED(nsHTMLTemplateElement, nsGenericElement)


NS_HTML_CONTENT_INTERFACE_MAP_BEGIN(nsHTMLTemplateElement, nsGenericHTMLElement)
  NS_INTERFACE_MAP_ENTRY(nsIRZHTMLTemplateElement)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(HTMLSpanElement)
NS_HTML_CONTENT_INTERFACE_MAP_END


nsIDOMDocumentFragment*
nsHTMLTemplateElement::GetContentFragment()
{
  if (!mContent && mNodeInfo) {
    NS_NewDocumentFragment(getter_AddRefs(mContent),
                           mNodeInfo->NodeInfoManager());
  }
  return mContent;
}

NS_IMETHODIMP
nsHTMLTemplateElement::CloneNode(PRBool aDeep, nsIDOMNode** aReturn)
{
  *aReturn = nsnull;

  nsHTMLTemplateElement* it = new nsHTMLTemplateElement(mNodeInfo);
  if (!it) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  nsCOMPtr<nsIDOMNode> kungFuDeathGrip(NS_STATIC_CAST(nsIDOMHTMLElement*, it));

  nsresult rv = CopyInnerTo(it, aDeep);
  NS_ENSURE_SUCCESS(rv, rv);

  /* HTML5: deep-cloning a <template> also clones its template contents
     DocumentFragment into the clone's content fragment. */
  if (aDeep && mContent) {
    nsCOMPtr<nsIDOMNode> clonedNode;
    rv = mContent->CloneNode(PR_TRUE, getter_AddRefs(clonedNode));
    NS_ENSURE_SUCCESS(rv, rv);

    nsCOMPtr<nsIDOMDocumentFragment> clonedFrag(do_QueryInterface(clonedNode));
    if (clonedFrag) {
      it->mContent = clonedFrag;
    }
  }

  kungFuDeathGrip.swap(*aReturn);
  return NS_OK;
}

nsresult
nsHTMLTemplateElement::GetInnerHTML(nsAString& aInnerHTML)
{
  aInnerHTML.Truncate();

  nsIDOMDocumentFragment* frag = GetContentFragment();
  if (!frag) {
    return NS_OK;
  }

  nsCOMPtr<nsIDocument> doc = GetOwnerDoc();
  if (!doc) {
    return NS_OK;
  }

  nsAutoString contentType;
  if (!doc->IsCaseSensitive()) {
    contentType.AssignLiteral("text/html");
  } else {
    doc->GetContentType(contentType);
  }

  nsCOMPtr<nsIDocumentEncoder> docEncoder;
  docEncoder =
    do_CreateInstance(PromiseFlatCString(
        nsDependentCString(NS_DOC_ENCODER_CONTRACTID_BASE) +
        NS_ConvertUTF16toUTF8(contentType)
      ).get());
  if (!docEncoder && doc->IsCaseSensitive()) {
    contentType.AssignLiteral("application/xml");
    docEncoder = do_CreateInstance(NS_DOC_ENCODER_CONTRACTID_BASE "application/xml");
  }

  NS_ENSURE_TRUE(docEncoder, NS_ERROR_FAILURE);

  docEncoder->Init(doc, contentType,
                   nsIDocumentEncoder::OutputEncodeBasicEntities |
                   nsIDocumentEncoder::OutputLFLineBreak |
                   nsIDocumentEncoder::OutputRaw);

  nsCOMPtr<nsIDOMRange> range(new nsRange);
  NS_ENSURE_TRUE(range, NS_ERROR_OUT_OF_MEMORY);

  nsresult rv = range->SelectNodeContents(frag);
  NS_ENSURE_SUCCESS(rv, rv);

  docEncoder->SetRange(range);
  docEncoder->EncodeToString(aInnerHTML);

  return rv;
}

nsresult
nsHTMLTemplateElement::SetInnerHTML(const nsAString& aInnerHTML)
{
  nsIDOMDocumentFragment* frag = GetContentFragment();
  NS_ENSURE_TRUE(frag, NS_ERROR_OUT_OF_MEMORY);

  nsresult rv = NS_OK;

  nsCOMPtr<nsIContent> fragContent(do_QueryInterface(frag));
  if (fragContent) {
    while (fragContent->GetChildCount() > 0) {
      fragContent->RemoveChildAt(fragContent->GetChildCount() - 1, PR_FALSE);
    }
  }

  nsCOMPtr<nsIDOMRange> range = new nsRange;
  NS_ENSURE_TRUE(range, NS_ERROR_OUT_OF_MEMORY);

  nsCOMPtr<nsIDOMNSRange> nsrange(do_QueryInterface(range, &rv));
  NS_ENSURE_SUCCESS(rv, rv);

  nsCOMPtr<nsIDOMNode> thisNode(do_QueryInterface(NS_STATIC_CAST(nsIContent*,
                                                                 this)));
  rv = range->SelectNodeContents(thisNode);
  NS_ENSURE_SUCCESS(rv, rv);

  nsCOMPtr<nsIDocument> doc = GetOwnerDoc();
  nsCOMPtr<nsIScriptLoader> loader;
  PRBool scripts_enabled = PR_FALSE;

  if (doc) {
    loader = doc->GetScriptLoader();
    if (loader) {
      loader->GetEnabled(&scripts_enabled);
    }
  }

  if (scripts_enabled) {
    loader->SetEnabled(PR_FALSE);
  }

  nsCOMPtr<nsIDOMDocumentFragment> df;
  rv = nsrange->CreateContextualFragment(aInnerHTML, getter_AddRefs(df));

  if (NS_SUCCEEDED(rv) && df) {
    nsCOMPtr<nsIDOMNode> tmpNode;
    rv = frag->AppendChild(df, getter_AddRefs(tmpNode));
  }

  if (scripts_enabled) {
    loader->SetEnabled(PR_TRUE);
  }

  return rv;
}
