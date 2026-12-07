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

/* RetroZilla (card 053): FormData window builtin.  Entries are stored in a
   JS array; __body() serializes multipart/form-data and __contentType()
   returns the matching Content-Type.  nsXMLHttpRequest::Send() detects the
   __rzFormData marker and calls these. */

#include "nsDOMFormData.h"
#include "shims/nsRZShimRegistry.h"

class nsGlobalWindow;


/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kRZFormDataShimJSChunks[] = {
  "(function(){",
  "  var w = window;",
  "  if (!w || w.__rzFormDataInstalled) return;",
  "  w.__rzFormDataInstalled = true;",
  "  function RZFormData(form){",
  "    this.__rzFormData = true;",
  "    this.__entries = [];",
  "    this.__boundary = '----RetroZillaFormBoundary' + Math.floor(Math.random() * 1000000000);",
  "  }",
  "  RZFormData.prototype.append = function(name, value, filename){",
  "    this.__entries.push({ name: String(name), value: value, filename: filename });",
  "  };",
  "  RZFormData.prototype.get = function(name){",
  "    for (var i = 0; i < this.__entries.length; i++){",
  "      if (this.__entries[i].name == name) return this.__entries[i].value;",
  "    }",
  "    return null;",
  "  };",
  "  RZFormData.prototype.__body = function(){",
  "    var b = this.__boundary;",
  "    var body = '';",
  "    for (var i = 0; i < this.__entries.length; i++){",
  "      var e = this.__entries[i];",
  "      var v = (e.value && e.value.__data !== undefined) ? e.value.__data : String(e.value);",
  "      body += '--' + b + '\\r\\n';",
  "      body += 'Content-Disposition: form-data; name=\"' + e.name + '\"';",
  "      if (e.filename) body += '; filename=\"' + e.filename + '\"';",
  "      body += '\\r\\n\\r\\n';",
  "      body += v + '\\r\\n';",
  "    }",
  "    body += '--' + b + '--\\r\\n';",
  "    return body;",
  "  };",
  "  RZFormData.prototype.__contentType = function(){",
  "    return 'multipart/form-data; boundary=' + this.__boundary;",
  "  };",
  "  w.FormData = RZFormData;",
  "})();",
};

static const char* const kRZFormDataShimDGlobals[] = {
  "FormData",
  nsnull
};

const RZShimDescriptor gRZFormDataShimDescriptor = {
  "rz-dom-formdata-shim",
  "rz-dom-formdata-shim",
  kRZFormDataShimJSChunks,
  NS_ARRAY_LENGTH(kRZFormDataShimJSChunks),
  kRZFormDataShimDGlobals,
  NS_ARRAY_LENGTH(kRZFormDataShimDGlobals) - 1,
  RZ_SHIM_FLAG_LAZY
};

PRBool
RZInstallFormDataShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZFormDataShimDescriptor);
}
