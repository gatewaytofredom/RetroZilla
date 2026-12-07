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

#ifndef nsRZShimRegistry_h___
#define nsRZShimRegistry_h___

#include "nscore.h"
#include "prtypes.h"
#include "jsapi.h"

class nsGlobalWindow;

/* RetroZilla (card 098): evaluate a shim script on a window global using
   the window's own script context and principal.  Plain JS_EvaluateScript
   from inside the resolve hook runs without principals and is rejected
   (or crashes), which is why the shims never took effect. */
PRBool RZShimEvalOnWindow(nsGlobalWindow* aWin, JSObject* aGlobal,
                          const char* aScript, const char* aFileName);

/* RetroZilla (card 098): install every window shim on a freshly loaded
   inner window.  Called from nsGlobalWindow::SetNewDocument, i.e. on the
   window's own context with the document principal, before any page
   script runs. */
void RZInstallWindowShims(nsGlobalWindow* aWin);

/* RetroZilla (card 155): defined in dom/src/base/shims/nsRZConsoleShim.cpp */
PRBool RZInstallConsoleShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 156): defined in dom/src/base/shims/nsRZPerformanceShim.cpp */
PRBool RZInstallPerformanceShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 062): defined in dom/src/base/shims/nsRZWebSocketShim.cpp */
PRBool RZInstallWebSocketShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 091): defined in dom/src/base/shims/nsRZWebComponentsShim.cpp */
PRBool RZInstallWebComponentsShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 157): defined in dom/src/base/shims/nsRZInnerTextShim.cpp */
PRBool RZInstallInnerTextShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 154): defined in dom/src/base/shims/nsRZDOMMiscShim.cpp */
PRBool RZInstallDOMMiscShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 052): defined in content/html/content/src/nsGenericHTMLElement.cpp */
PRBool RZInstallDOMShims(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 053): defined in content/base/src/nsDOMBlob.cpp / nsDOMFormData.cpp */
PRBool RZInstallBlobShims(nsGlobalWindow* aWin, JSObject* aGlobal);
PRBool RZInstallFormDataShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 054): defined in content/base/src/nsDOMMutationObserver.cpp */
PRBool RZInstallMutationObserverShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 055): defined in layout/base/nsDOMObservers.cpp */
PRBool RZInstallObserversShim(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 061): defined in content/base/src/nsDOMFetchTypes.cpp */
PRBool RZInstallFetchShims(nsGlobalWindow* aWin, JSObject* aGlobal);

/* RetroZilla (card 098): defined in content/base/src/nsRZDataset.cpp */
nsresult RZDefineDatasetFactory(JSContext* aCx, JSObject* aGlobal);

#endif /* nsRZShimRegistry_h___ */
