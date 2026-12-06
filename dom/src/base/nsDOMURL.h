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
 * ***** END LICENSE BLOCK ***** */

#ifndef nsDOMURL_h___
#define nsDOMURL_h___

class nsGlobalWindow;

#include "jsapi.h"
#include "prtypes.h"

/* RetroZilla (card 050): built-in window.URL / window.URLSearchParams.
   The implementation is a self-contained JS snippet (no XPCOM contract
   needed in this tree); InstallBuiltins defines both constructors on a
   window's global object. */
class nsDOMURL {
public:
  /* Define window.URL and window.URLSearchParams on aGlobal if absent.
     Returns PR_TRUE on success. */
  static PRBool InstallBuiltins(nsGlobalWindow* aWin, JSObject* aGlobal);
};

#endif /* nsDOMURL_h___ */
