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
#include "nsString.h"

/* RetroZilla (card 156): High Resolution Time, legacy Navigation Timing,
   and User Timing shim (window.performance).
   Preserves any pre-existing window.performance.
   Strict ES3 syntax for SpiderMonkey 1.7, and split across string literals
   strictly under VC6 SP5's 2,048-byte single string literal limit (C2026). */
PRBool RZInstallPerformanceShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  static const char kPerfShimPart1[] =
    "(function(win) {\n"
    "  if (!win) return;\n"
    "  if (typeof win.performance !== 'undefined' && win.performance !== null) return;\n"
    "  var hasOwn = Object.prototype.hasOwnProperty;\n"
    "  var origin;\n"
    "  try { origin = (new Date()).getTime(); } catch (e) { origin = 0; }\n"
    "  if (typeof origin !== 'number' || isNaN(origin)) origin = 0;\n"
    "  var lastNow = 0;\n"
    "  var entries = [];\n"
    "  function getNow() {\n"
    "    var cur;\n"
    "    try { cur = (new Date()).getTime() - origin; } catch (e) { cur = lastNow; }\n"
    "    if (typeof cur !== 'number' || isNaN(cur) || cur < lastNow) {\n"
    "      cur = lastNow;\n"
    "    } else {\n"
    "      lastNow = cur;\n"
    "    }\n"
    "    return cur;\n"
    "  }\n"
    "  function entryToJSON() {\n"
    "    var obj = {\n"
    "      name: this.name,\n"
    "      entryType: this.entryType,\n"
    "      startTime: this.startTime,\n"
    "      duration: this.duration\n"
    "    };\n"
    "    if (typeof this.detail !== 'undefined') obj.detail = this.detail;\n"
    "    return obj;\n"
    "  }\n"
    "  var timing = {\n"
    "    navigationStart: origin,\n"
    "    unloadEventStart: 0,\n"
    "    unloadEventEnd: 0,\n"
    "    redirectStart: 0,\n"
    "    redirectEnd: 0,\n"
    "    fetchStart: origin,\n"
    "    domainLookupStart: origin,\n"
    "    domainLookupEnd: origin,\n"
    "    connectStart: origin,\n"
    "    connectEnd: origin,\n"
    "    secureConnectionStart: 0,\n"
    "    requestStart: origin,\n"
    "    responseStart: origin,\n"
    "    responseEnd: origin,\n"
    "    domLoading: origin,\n"
    "    domInteractive: origin,\n"
    "    domContentLoadedEventStart: origin,\n"
    "    domContentLoadedEventEnd: origin,\n"
    "    domComplete: origin,\n"
    "    loadEventStart: origin,\n"
    "    loadEventEnd: origin\n"
    "  };\n";

  static const char kPerfShimPart2[] =
    "  var navigation = {\n"
    "    type: 0,\n"
    "    redirectCount: 0,\n"
    "    TYPE_NAVIGATE: 0,\n"
    "    TYPE_RELOAD: 1,\n"
    "    TYPE_BACK_FORWARD: 2,\n"
    "    TYPE_RESERVED: 255\n"
    "  };\n"
    "  function sortEntries(list) {\n"
    "    var i, j, cur;\n"
    "    for (i = 1; i < list.length; i++) {\n"
    "      cur = list[i];\n"
    "      j = i - 1;\n"
    "      while (j >= 0 && list[j].startTime > cur.startTime) {\n"
    "        list[j + 1] = list[j];\n"
    "        j--;\n"
    "      }\n"
    "      list[j + 1] = cur;\n"
    "    }\n"
    "    return list;\n"
    "  }\n"
    "  function resolveMarkTime(ref) {\n"
    "    if (typeof ref === 'number') {\n"
    "      return isNaN(ref) ? 0 : ref;\n"
    "    }\n"
    "    var name = String(ref);\n"
    "    var i;\n"
    "    for (i = entries.length - 1; i >= 0; i--) {\n"
    "      if (entries[i].entryType === 'mark' && entries[i].name === name) {\n"
    "        return entries[i].startTime;\n"
    "      }\n"
    "    }\n"
    "    if (hasOwn.call(timing, name) && typeof timing[name] === 'number') {\n"
    "      if (name === 'navigationStart' || timing[name] === 0) return 0;\n"
    "      return timing[name] - origin;\n"
    "    }\n"
    "    throw new SyntaxError(\"The mark '\" + name + \"' does not exist.\");\n"
    "  }\n"
    "  function makeEntry(name, entryType, startTime, duration, detail) {\n"
    "    return {\n"
    "      name: String(name),\n"
    "      entryType: entryType,\n"
    "      startTime: startTime,\n"
    "      duration: duration,\n"
    "      detail: typeof detail === 'undefined' ? null : detail,\n"
    "      toJSON: entryToJSON\n"
    "    };\n"
    "  }\n"
    "  function clearByType(entryType, name) {\n"
    "    var hasName = typeof name !== 'undefined';\n"
    "    var target = hasName ? String(name) : '';\n"
    "    var next = [];\n"
    "    var i;\n"
    "    for (i = 0; i < entries.length; i++) {\n"
    "      var e = entries[i];\n"
    "      if (e.entryType === entryType && (!hasName || e.name === target)) continue;\n"
    "      next.push(e);\n"
    "    }\n"
    "    entries = next;\n"
    "  }\n";

  static const char kPerfShimPart3[] =
    "  win.performance = {\n"
    "    timeOrigin: origin,\n"
    "    timing: timing,\n"
    "    navigation: navigation,\n"
    "    now: function() {\n"
    "      return getNow();\n"
    "    },\n"
    "    mark: function(name, options) {\n"
    "      var st = getNow();\n"
    "      var detail = null;\n"
    "      if (options && typeof options === 'object') {\n"
    "        if (typeof options.startTime === 'number' && !isNaN(options.startTime)) {\n"
    "          st = options.startTime;\n"
    "        }\n"
    "        if (hasOwn.call(options, 'detail')) detail = options.detail;\n"
    "      }\n"
    "      var entry = makeEntry(name, 'mark', st, 0, detail);\n"
    "      entries.push(entry);\n"
    "      return entry;\n"
    "    },\n";

  static const char kPerfShimPart4[] =
    "    measure: function(name, startOrOpts, endMark) {\n"
    "      var startTime = 0;\n"
    "      var endTime;\n"
    "      var duration;\n"
    "      var detail = null;\n"
    "      if (startOrOpts && typeof startOrOpts === 'object') {\n"
    "        var hasStart = typeof startOrOpts.start !== 'undefined' && startOrOpts.start !== null;\n"
    "        var hasEnd = typeof startOrOpts.end !== 'undefined' && startOrOpts.end !== null;\n"
    "        var hasDur = typeof startOrOpts.duration !== 'undefined' && startOrOpts.duration !== null;\n"
    "        if (hasOwn.call(startOrOpts, 'detail')) detail = startOrOpts.detail;\n"
    "        if (hasStart && hasEnd) {\n"
    "          startTime = resolveMarkTime(startOrOpts.start);\n"
    "          endTime = resolveMarkTime(startOrOpts.end);\n"
    "          duration = endTime - startTime;\n"
    "        } else if (hasStart && hasDur) {\n"
    "          startTime = resolveMarkTime(startOrOpts.start);\n"
    "          duration = Number(startOrOpts.duration);\n"
    "        } else if (hasDur && hasEnd) {\n"
    "          endTime = resolveMarkTime(startOrOpts.end);\n"
    "          duration = Number(startOrOpts.duration);\n"
    "          startTime = endTime - duration;\n"
    "        } else if (hasStart) {\n"
    "          startTime = resolveMarkTime(startOrOpts.start);\n"
    "          duration = getNow() - startTime;\n"
    "        } else if (hasEnd) {\n"
    "          startTime = 0;\n"
    "          duration = resolveMarkTime(startOrOpts.end);\n"
    "        } else {\n"
    "          startTime = 0;\n"
    "          duration = getNow();\n"
    "        }\n"
    "      } else {\n"
    "        startTime = (typeof startOrOpts !== 'undefined' && startOrOpts !== null)\n"
    "          ? resolveMarkTime(startOrOpts) : 0;\n"
    "        endTime = (typeof endMark !== 'undefined' && endMark !== null)\n"
    "          ? resolveMarkTime(endMark) : getNow();\n"
    "        duration = endTime - startTime;\n"
    "      }\n"
    "      var entry = makeEntry(name, 'measure', startTime, duration, detail);\n"
    "      entries.push(entry);\n"
    "      return entry;\n"
    "    },\n";

  static const char kPerfShimPart5[] =
    "    clearMarks: function(name) {\n"
    "      clearByType('mark', name);\n"
    "    },\n"
    "    clearMeasures: function(name) {\n"
    "      clearByType('measure', name);\n"
    "    },\n"
    "    getEntries: function() {\n"
    "      var out = [];\n"
    "      var i;\n"
    "      for (i = 0; i < entries.length; i++) out.push(entries[i]);\n"
    "      return sortEntries(out);\n"
    "    },\n"
    "    getEntriesByType: function(type) {\n"
    "      var t = String(type);\n"
    "      var out = [];\n"
    "      var i;\n"
    "      for (i = 0; i < entries.length; i++) {\n"
    "        if (entries[i].entryType === t) out.push(entries[i]);\n"
    "      }\n"
    "      return sortEntries(out);\n"
    "    },\n"
    "    getEntriesByName: function(name, type) {\n"
    "      var n = String(name);\n"
    "      var hasType = typeof type !== 'undefined';\n"
    "      var t = hasType ? String(type) : '';\n"
    "      var out = [];\n"
    "      var i;\n"
    "      for (i = 0; i < entries.length; i++) {\n"
    "        var e = entries[i];\n"
    "        if (e.name === n && (!hasType || e.entryType === t)) out.push(e);\n"
    "      }\n"
    "      return sortEntries(out);\n"
    "    },\n"
    "    clearResourceTimings: function() {},\n"
    "    setResourceTimingBufferSize: function() {},\n"
    "    toJSON: function() {\n"
    "      return {\n"
    "        timeOrigin: origin,\n"
    "        timing: timing,\n"
    "        navigation: navigation\n"
    "      };\n"
    "    }\n"
    "  };\n"
    "})(this);\n";

  nsCAutoString script;
  script.Append(kPerfShimPart1);
  script.Append(kPerfShimPart2);
  script.Append(kPerfShimPart3);
  script.Append(kPerfShimPart4);
  script.Append(kPerfShimPart5);

  return RZShimEvalOnWindow(aWin, aGlobal, script.get(), "rz-dom-performance-shim");
}
