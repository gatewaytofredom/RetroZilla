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

#include "nsRZShimRegistry.h"

#include "nsGlobalWindow.h"
#include "nsIScriptContext.h"
#include "nsString.h"
#include "nsDOMURL.h"
#include "nsDOMEvent.h"

/* RetroZilla (card 098): evaluate a shim script on a window global using
   the window's own script context and principal.  Plain JS_EvaluateScript
   from inside the resolve hook runs without principals and is rejected
   (or crashes), which is why the shims never took effect. */
PRBool
RZShimEvalOnWindow(nsGlobalWindow *aWin, JSObject *aGlobal,
                   const char *aScript, const char *aFileName)
{
  if (!aWin || !aGlobal || !aScript) {
    return PR_FALSE;
  }
  nsIScriptContext *scx = aWin->GetContextInternal();
  if (!scx || !scx->GetNativeContext()) {
    return PR_FALSE;
  }
  /* Pass a null principal so EvaluateString derives it from the global
     object (nsIScriptObjectPrincipal) — the same path page scripts use. */
  NS_ConvertUTF8toUTF16 src(aScript);
  PRBool is_undefined = PR_TRUE;
  nsresult rv = scx->EvaluateString(src, aGlobal, nsnull, aFileName, 0,
                                    nsnull, nsnull, &is_undefined);
  return NS_SUCCEEDED(rv) ? PR_TRUE : PR_FALSE;
}

/* RetroZilla (card 098): install every window shim on a freshly loaded
   inner window.  Called from nsGlobalWindow::SetNewDocument, i.e. on the
   window's own context with the document principal, before any page
   script runs.  Evaluating the shims inside the resolve hook instead ran
   without a subject principal (security vetoes) and could crash the
   chrome window during startup. */
void
RZInstallWindowShims(nsGlobalWindow *aWin)
{
  if (!aWin || !aWin->GetGlobalJSObject()) {
    return;
  }
  JSObject *g = aWin->GetGlobalJSObject();
  {
    nsIScriptContext *fscx = aWin->GetContextInternal();
    JSContext *fcx = fscx ? (JSContext*) fscx->GetNativeContext() : nsnull;
    if (fcx) {
      RZDefineDatasetFactory(fcx, g);
    }
  }
  RZInstallConsoleShim(aWin, g);
  RZInstallPerformanceShim(aWin, g);
  nsDOMURL::InstallBuiltins(aWin, g);
  nsDOMCustomEvent::InstallEventConstructors(aWin, g);
  RZInstallFormDataShim(aWin, g);
  RZInstallBlobShims(aWin, g);
  RZInstallFetchShims(aWin, g);
  RZInstallMutationObserverShim(aWin, g);
  RZInstallWebSocketShim(aWin, g);
  RZInstallObserversShim(aWin, g);
  RZInstallWebComponentsShim(aWin, g);
  RZInstallInnerTextShim(aWin, g);
  RZInstallDOMMiscShim(aWin, g);
  RZInstallDOMShims(aWin, g);
}
