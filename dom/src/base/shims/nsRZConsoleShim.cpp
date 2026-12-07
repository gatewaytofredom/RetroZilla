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

/* RetroZilla (card 155): WHATWG Console API shim (window.console).
   Preserves any existing window.console (e.g. Firebug/Venkman).
   Strict ES3 syntax so SpiderMonkey 1.7 evaluates it cleanly without
   relying on ES5+ helpers, and all methods accept arbitrary arguments
   without ever throwing. */
/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kConsoleShimChunks[] = {
  "(function(win) {\n",
  "  if (!win) return;\n",
  "  if (typeof win.console !== 'undefined' && win.console !== null) return;\n",
  "  var counts = {};\n",
  "  var timers = {};\n",
  "  var groupDepth = 0;\n",
  "  var hasOwn = Object.prototype.hasOwnProperty;\n",
  "  function safeKey(label) {\n",
  "    var s;\n",
  "    if (typeof label === 'undefined') {\n",
  "      s = 'default';\n",
  "    } else {\n",
  "      try { s = String(label); } catch (e) { s = 'default'; }\n",
  "    }\n",
  "    return 'k_' + s;\n",
  "  }\n",
  "  function nowMs() {\n",
  "    try { return new Date().getTime(); } catch (e) { return 0; }\n",
  "  }\n",
  "  function makeNoop() {\n",
  "    return function() {};\n",
  "  }\n",
  "  win.console = {\n",
  "    log: makeNoop(),\n",
  "    info: makeNoop(),\n",
  "    warn: makeNoop(),\n",
  "    error: makeNoop(),\n",
  "    debug: makeNoop(),\n",
  "    trace: makeNoop(),\n",
  "    dir: makeNoop(),\n",
  "    dirxml: makeNoop(),\n",
  "    table: makeNoop(),\n",
  "    clear: function() {\n",
  "      groupDepth = 0;\n",
  "    },\n",
  "    assert: function(cond) {\n",
  "      try { if (cond) return; } catch (e) {}\n",
  "    },\n",
  "    count: function(label) {\n",
  "      try {\n",
  "        var k = safeKey(label);\n",
  "        counts[k] = hasOwn.call(counts, k) ? (counts[k] + 1) : 1;\n",
  "      } catch (e) {}\n",
  "    },\n",
  "    countReset: function(label) {\n",
  "      try {\n",
  "        var k = safeKey(label);\n",
  "        if (hasOwn.call(counts, k)) delete counts[k];\n",
  "      } catch (e) {}\n",
  "    },\n",
  "    group: function() {\n",
  "      groupDepth++;\n",
  "    },\n",
  "    groupCollapsed: function() {\n",
  "      groupDepth++;\n",
  "    },\n",
  "    groupEnd: function() {\n",
  "      if (groupDepth > 0) groupDepth--;\n",
  "    },\n",
  "    time: function(label) {\n",
  "      try {\n",
  "        var k = safeKey(label);\n",
  "        if (!hasOwn.call(timers, k)) timers[k] = nowMs();\n",
  "      } catch (e) {}\n",
  "    },\n",
  "    timeLog: function(label) {\n",
  "      try {\n",
  "        var k = safeKey(label);\n",
  "        if (hasOwn.call(timers, k)) { var dt = nowMs() - timers[k]; void dt; }\n",
  "      } catch (e) {}\n",
  "    },\n",
  "    timeEnd: function(label) {\n",
  "      try {\n",
  "        var k = safeKey(label);\n",
  "        if (hasOwn.call(timers, k)) delete timers[k];\n",
  "      } catch (e) {}\n",
  "    },\n",
  "    profile: makeNoop(),\n",
  "    profileEnd: makeNoop()\n",
  "  };\n",
  "})(this);\n",
};

static const char* const kRZConsoleShimGlobals[] = {
  "console",
  nsnull
};

const RZShimDescriptor gRZConsoleShimDescriptor = {
  "rz-dom-console-shim",
  "rz-dom-console-shim",
  kConsoleShimChunks,
  NS_ARRAY_LENGTH(kConsoleShimChunks),
  kRZConsoleShimGlobals,
  NS_ARRAY_LENGTH(kRZConsoleShimGlobals) - 1,
  RZ_SHIM_FLAG_LAZY
};

PRBool RZInstallConsoleShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZConsoleShimDescriptor);
}
