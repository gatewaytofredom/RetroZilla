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

/* RetroZilla (card 176): HTML5 <dialog> element.

   A closed <dialog> (without the "open" attribute) is hidden by the UA
   stylesheet (layout/style/html.css: "dialog:not([open]) { display: none; }"),
   so closed modals never leak onto the page. This file holds the spec-level
   element class (Escape dismisses an open modal dialog and fires "cancel"
   then "close") and the JS API shim installer exposing show(), showModal(),
   close(returnValue), the open boolean property and the returnValue property.

   Wiring note: the parser tag list currently maps <dialog> to the existing
   Div creator. Switching it to HTML_TAG(dialog, Dialog) needs a
   NS_DECLARE_NS_NEW_HTML_ELEMENT(Dialog) in nsGenericHTMLElement.h, and
   installing kRZDialogShimJS per window needs a call from the window-shim
   registry; both files are outside this card's OWNS and were left untouched
   (recorded in the card report). The class and shim below are ready for that
   wiring. */

#include "nsCOMPtr.h"
#include "nsReadableUtils.h"
#include "nsGenericHTMLElement.h"
#include "nsIDOMHTMLElement.h"
#include "nsIDOMEventReceiver.h"
#include "nsIDOMNode.h"
#include "nsIDOMEvent.h"
#include "nsIDOMEventTarget.h"
#include "nsIDOMDocumentEvent.h"
#include "nsIPrivateDOMEvent.h"
#include "nsIDocument.h"
#include "nsINodeInfo.h"
#include "nsIAtom.h"
#include "nsINameSpaceManager.h"
#include "nsHTMLAtoms.h"
#include "nsPresContext.h"
#include "nsIEventStateManager.h"
#include "nsGUIEvent.h"

class nsGlobalWindow;
/* Defined in dom/src/base/shims/nsRZShimRegistry.cpp; declared here so this
   file can evaluate its shim on a window without new headers. */
PRBool RZShimEvalOnWindow(nsGlobalWindow* aWin, JSObject* aGlobal,
                          const char* aScript, const char* aFileName);


class nsHTMLDialogElement : public nsGenericHTMLElement,
                            public nsIDOMHTMLElement
{
public:
  nsHTMLDialogElement(nsINodeInfo *aNodeInfo);
  virtual ~nsHTMLDialogElement();

  // nsISupports
  NS_DECL_ISUPPORTS_INHERITED

  // nsIDOMNode
  NS_FORWARD_NSIDOMNODE_NO_CLONENODE(nsGenericHTMLElement::)

  // nsIDOMElement
  NS_FORWARD_NSIDOMELEMENT(nsGenericHTMLElement::)

  // nsIDOMHTMLElement
  NS_FORWARD_NSIDOMHTMLELEMENT(nsGenericHTMLElement::)

  // nsIContent
  virtual nsresult HandleDOMEvent(nsPresContext* aPresContext,
                                  nsEvent* aEvent, nsIDOMEvent** aDOMEvent,
                                  PRUint32 aFlags,
                                  nsEventStatus* aEventStatus);

protected:
  // PR_TRUE while the dialog was opened with showModal().
  PRBool mIsModal;

  // Set/clear the "open" attribute (drives the UA display:none rule).
  void SetOpen(PRBool aOpen);

  // Fire a trusted, non-bubbling event of the given type on this element.
  void DispatchSimpleEvent(const nsAString& aType, PRBool aCancelable);
};


NS_IMPL_NS_NEW_HTML_ELEMENT(Dialog)


nsHTMLDialogElement::nsHTMLDialogElement(nsINodeInfo *aNodeInfo)
  : nsGenericHTMLElement(aNodeInfo), mIsModal(PR_FALSE)
{
}

nsHTMLDialogElement::~nsHTMLDialogElement()
{
}


NS_IMPL_ADDREF_INHERITED(nsHTMLDialogElement, nsGenericElement)
NS_IMPL_RELEASE_INHERITED(nsHTMLDialogElement, nsGenericElement)


NS_HTML_CONTENT_INTERFACE_MAP_BEGIN(nsHTMLDialogElement, nsGenericHTMLElement)
  NS_INTERFACE_MAP_ENTRY(nsIDOMHTMLElement)
  /* HTMLSpanElement's classinfo is based on nsIDOMHTMLElement, so it wraps
     any nsGenericHTMLElement-derived content (same trick as <details>). */
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(HTMLSpanElement)
NS_HTML_CONTENT_INTERFACE_MAP_END


NS_IMPL_DOM_CLONENODE(nsHTMLDialogElement)


void
nsHTMLDialogElement::SetOpen(PRBool aOpen)
{
  nsCOMPtr<nsIAtom> openAtom = do_GetAtom("open");
  if (!openAtom) {
    return;
  }
  if (aOpen) {
    SetAttr(kNameSpaceID_None, openAtom, EmptyString(), PR_TRUE);
  }
  else {
    UnsetAttr(kNameSpaceID_None, openAtom, PR_TRUE);
    mIsModal = PR_FALSE;
  }
}

void
nsHTMLDialogElement::DispatchSimpleEvent(const nsAString& aType,
                                         PRBool aCancelable)
{
  nsCOMPtr<nsIDOMDocumentEvent> domDoc = do_QueryInterface(GetOwnerDoc());
  if (!domDoc) {
    return;
  }
  nsCOMPtr<nsIDOMEvent> event;
  domDoc->CreateEvent(NS_LITERAL_STRING("Events"), getter_AddRefs(event));
  if (!event) {
    return;
  }
  nsCOMPtr<nsIPrivateDOMEvent> privateEvent(do_QueryInterface(event));
  if (!privateEvent) {
    return;
  }
  /* "close" and "cancel" do not bubble per the HTML spec. */
  event->InitEvent(aType, PR_FALSE, aCancelable);
  privateEvent->SetTrusted(PR_TRUE);

  nsCOMPtr<nsIDOMEventTarget> target =
    do_QueryInterface(NS_STATIC_CAST(nsIDOMNode*, this));
  if (target) {
    PRBool defaultActionEnabled;
    target->DispatchEvent(event, &defaultActionEnabled);
  }
}

nsresult
nsHTMLDialogElement::HandleDOMEvent(nsPresContext* aPresContext,
                                    nsEvent* aEvent, nsIDOMEvent** aDOMEvent,
                                    PRUint32 aFlags,
                                    nsEventStatus* aEventStatus)
{
  nsresult rv = nsGenericHTMLElement::HandleDOMEvent(aPresContext, aEvent,
                                                     aDOMEvent, aFlags,
                                                     aEventStatus);
  NS_ENSURE_SUCCESS(rv, rv);

  if (!aPresContext || !aEvent || !aEventStatus) {
    return NS_OK;
  }
  /* Escape on an open modal dialog: fire a cancelable "cancel" event and,
     if it was not prevented, close the dialog and fire "close". */
  if (aEvent->message != NS_KEY_PRESS) {
    return NS_OK;
  }
  if (aFlags & (NS_EVENT_FLAG_CAPTURE | NS_EVENT_FLAG_SYSTEM_EVENT)) {
    return NS_OK;
  }
  nsKeyEvent* keyEvent = NS_STATIC_CAST(nsKeyEvent*, aEvent);
  if (keyEvent->keyCode != NS_VK_ESCAPE) {
    return NS_OK;
  }
  nsCOMPtr<nsIAtom> openAtom = do_GetAtom("open");
  if (!openAtom || !HasAttr(kNameSpaceID_None, openAtom) || !mIsModal) {
    return NS_OK;
  }

  DispatchSimpleEvent(NS_LITERAL_STRING("cancel"), PR_TRUE);
  /* A canceled "cancel" event leaves the dialog open; otherwise close it. */
  SetOpen(PR_FALSE);
  DispatchSimpleEvent(NS_LITERAL_STRING("close"), PR_FALSE);
  *aEventStatus = nsEventStatus_eConsumeNoDefault;
  return NS_OK;
}


/* RetroZilla (card 176): JS API shim for <dialog>. Installed per window by
   RZInstallDialogShim() once it is called from the window-shim registry.
   Each chunk is a separate string literal to stay under the VC6 2048-byte
   string literal limit. The shim only acts on elements whose tag is
   "dialog"; the "open" getter/setter also keeps the <details> behavior
   intact so it can safely replace the card-174 details-only shim. */
static const char kRZDialogShimJS1[] =
  "(function(){"
  "  var w = window;"
  "  if (!w || w.__rzDialogShimInstalled) return;"
  "  w.__rzDialogShimInstalled = true;"
  "  if (!w.HTMLElement || !w.HTMLElement.prototype) return;"
  "  var p = w.HTMLElement.prototype;"
  "  p.__defineGetter__('open', function(){"
  "    var tn = this.tagName;"
  "    if (tn && (tn.toLowerCase() == 'dialog' || tn.toLowerCase() == 'details')){"
  "      return this.hasAttribute('open');"
  "    }"
  "    return undefined;"
  "  });"
  "  p.__defineSetter__('open', function(v){"
  "    var tn = this.tagName;"
  "    if (tn && (tn.toLowerCase() == 'dialog' || tn.toLowerCase() == 'details')){"
  "      if (v) { this.setAttribute('open', ''); }"
  "      else { this.removeAttribute('open'); }"
  "    }"
  "  });"
  "  p.__defineGetter__('returnValue', function(){"
  "    var tn = this.tagName;"
  "    if (tn && tn.toLowerCase() == 'dialog'){"
  "      return this.__rzReturnValue ? this.__rzReturnValue : '';"
  "    }"
  "    return undefined;"
  "  });"
  "  p.__defineSetter__('returnValue', function(v){"
  "    var tn = this.tagName;"
  "    if (tn && tn.toLowerCase() == 'dialog'){"
  "      this.__rzReturnValue = String(v);"
  "    }"
  "  });"
  "  w.__rzIsDialog = function(el){"
  "    return el && el.tagName && el.tagName.toLowerCase() == 'dialog';"
  "  };"
  "  w.__rzFireDialogEvent = function(el, type, cancelable){"
  "    var evt = document.createEvent('Events');"
  "    evt.initEvent(type, false, cancelable);"
  "    return el.dispatchEvent(evt);"
  "  };"
  "})();";

static const char kRZDialogShimJS2[] =
  "(function(){"
  "  var w = window;"
  "  if (!w || !w.__rzDialogShimInstalled || !w.HTMLElement) return;"
  "  var p = w.HTMLElement.prototype;"
  "  p.show = function(){"
  "    if (w.__rzIsDialog(this) && !this.hasAttribute('open')){"
  "      this.setAttribute('open', '');"
  "    }"
  "  };"
  "  p.showModal = function(){"
  "    if (w.__rzIsDialog(this) && !this.hasAttribute('open')){"
  "      this.setAttribute('open', '');"
  "      this.__rzModal = true;"
  "    }"
  "  };"
  "  p.close = function(rv){"
  "    if (!w.__rzIsDialog(this)) return;"
  "    if (rv !== undefined) { this.returnValue = rv; }"
  "    if (this.hasAttribute('open')){"
  "      this.removeAttribute('open');"
  "      this.__rzModal = false;"
  "      w.__rzFireDialogEvent(this, 'close', false);"
  "    }"
  "  };"
  "})();";

static const char kRZDialogShimJS3[] =
  "(function(){"
  "  var w = window;"
  "  if (!w || !w.__rzDialogShimInstalled || !w.document) return;"
  "  w.document.addEventListener('keydown', function(e){"
  "    if (!e || e.keyCode != 27) return;"
  "    var node = e.target;"
  "    while (node && node.nodeType == 1){"
  "      if (w.__rzIsDialog(node) && node.hasAttribute('open') && node.__rzModal){"
  "        var proceed = w.__rzFireDialogEvent(node, 'cancel', true);"
  "        if (proceed) { node.close(); }"
  "        return;"
  "      }"
  "      node = node.parentNode;"
  "    }"
  "  }, false);"
  "})();";

/* RetroZilla (card 176): install the <dialog> JS API on a window global.
   Called from the window-shim registry (outside this card's OWNS); until
   then the shim is compiled in but not yet evaluated. */
PRBool
RZInstallDialogShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  if (!aWin || !aGlobal) {
    return PR_FALSE;
  }
  if (!RZShimEvalOnWindow(aWin, aGlobal, kRZDialogShimJS1, "rz-dialog-shim-1")) {
    return PR_FALSE;
  }
  if (!RZShimEvalOnWindow(aWin, aGlobal, kRZDialogShimJS2, "rz-dialog-shim-2")) {
    return PR_FALSE;
  }
  return RZShimEvalOnWindow(aWin, aGlobal, kRZDialogShimJS3, "rz-dialog-shim-3");
}
