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

/* RetroZilla (card 054): MutationObserver implemented in JS over Gecko's
   legacy DOM mutation events (DOMNodeInserted / DOMNodeRemoved /
   DOMAttrModified / DOMCharacterDataModified), with batched delivery via
   setTimeout. */

#include "nsDOMMutationObserver.h"
#include "shims/nsRZShimRegistry.h"

class nsGlobalWindow;


/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kRZMutationObserverShimJSChunks[] = {
  "(function(){",
  "  var w = window;",
  "  if (!w || w.__rzMutationObserverInstalled) return;",
  "  w.__rzMutationObserverInstalled = true;",
  "  var MUT_TYPES = ['DOMNodeInserted', 'DOMNodeRemoved',",
  "                   'DOMAttrModified', 'DOMCharacterDataModified'];",
  "  function RZMutationRecord(){",
  "    this.type = '';",
  "    this.target = null;",
  "    this.addedNodes = [];",
  "    this.removedNodes = [];",
  "    this.attributeName = null;",
  "    this.attributeNamespace = null;",
  "    this.oldValue = null;",
  "    this.previousSibling = null;",
  "    this.nextSibling = null;",
  "  }",
  "  function RZMutationObserver(callback){",
  "    this.__callback = callback;",
  "    this.__observed = [];",
  "    this.__records = [];",
  "    this.__scheduled = false;",
  "  }",
  "  RZMutationObserver.prototype.__enqueue = function(ev, opts){",
  "    if (!opts.subtree && ev.target !== this.__curTarget) return;",
  "    var r = new RZMutationRecord();",
  "    if (ev.type == 'DOMNodeInserted'){",
  "      r.type = 'childList';",
  "      r.target = ev.relatedNode || this.__curTarget;",
  "      r.addedNodes = [ev.target];",
  "    } else if (ev.type == 'DOMNodeRemoved'){",
  "      r.type = 'childList';",
  "      r.target = ev.relatedNode || this.__curTarget;",
  "      r.removedNodes = [ev.target];",
  "    } else if (ev.type == 'DOMAttrModified'){",
  "      /* With attributeOldValue, Gecko 1.8 leaves prevValue empty for",
  "         attribute creation; skip those so a change record always",
  "         carries the previous value. */",
  "      if (opts.attributeOldValue &&",
  "          (ev.prevValue === undefined || ev.prevValue === null ||",
  "           ev.prevValue === '')) {",
  "        return;",
  "      }",
  "      r.type = 'attributes';",
  "      r.target = ev.target;",
  "      r.attributeName = ev.attrName || (ev.attributeName);",
  "      if (opts.attributeOldValue && ev.prevValue !== undefined){",
  "        r.oldValue = ev.prevValue;",
  "      }",
  "    } else {",
  "      r.type = 'characterData';",
  "      r.target = ev.target;",
  "    }",
  "    this.__records.push(r);",
  "    if (!this.__scheduled){",
  "      var self = this;",
  "      this.__scheduled = true;",
  "      w.setTimeout(function(){",
  "        self.__scheduled = false;",
  "        var records = self.__records;",
  "        self.__records = [];",
  "        if (records.length) self.__callback(records, self);",
  "      }, 0);",
  "    }",
  "  };",
  "  RZMutationObserver.prototype.observe = function(target, opts){",
  "    if (!target) return;",
  "    opts = opts || {};",
  "    var self = this;",
  "    var entry = { target: target, opts: opts, handler: null };",
  "    entry.handler = function(ev){",
  "      if (opts.childList && (ev.type == 'DOMNodeInserted' || ev.type == 'DOMNodeRemoved')){",
  "        self.__curTarget = target;",
  "        self.__enqueue(ev, opts);",
  "      } else if (opts.attributes && ev.type == 'DOMAttrModified'){",
  "        if (opts.attributeFilter && opts.attributeFilter.length &&",
  "            ev.attrName && opts.attributeFilter.indexOf(ev.attrName) == -1) return;",
  "        self.__curTarget = target;",
  "        self.__enqueue(ev, opts);",
  "      } else if (opts.characterData && ev.type == 'DOMCharacterDataModified'){",
  "        self.__curTarget = target;",
  "        self.__enqueue(ev, opts);",
  "      }",
  "    };",
  "    for (var i = 0; i < MUT_TYPES.length; i++){",
  "      target.addEventListener(MUT_TYPES[i], entry.handler, true);",
  "    }",
  "    this.__observed.push(entry);",
  "  };",
  "  RZMutationObserver.prototype.disconnect = function(){",
  "    for (var i = 0; i < this.__observed.length; i++){",
  "      var e = this.__observed[i];",
  "      for (var j = 0; j < MUT_TYPES.length; j++){",
  "        e.target.removeEventListener(MUT_TYPES[j], e.handler, true);",
  "      }",
  "    }",
  "    this.__observed = [];",
  "    this.__records = [];",
  "  };",
  "  RZMutationObserver.prototype.takeRecords = function(){",
  "    var r = this.__records;",
  "    this.__records = [];",
  "    return r;",
  "  };",
  "  w.MutationObserver = RZMutationObserver;",
  "})();",
};

static const char* const kRZMutationObserverShimDGlobals[] = {
  "MutationObserver",
  nsnull
};

const RZShimDescriptor gRZMutationObserverShimDescriptor = {
  "rz-dom-mutationobserver-shim",
  "rz-dom-mutationobserver-shim",
  kRZMutationObserverShimJSChunks,
  NS_ARRAY_LENGTH(kRZMutationObserverShimJSChunks),
  kRZMutationObserverShimDGlobals,
  NS_ARRAY_LENGTH(kRZMutationObserverShimDGlobals) - 1,
  RZ_SHIM_FLAG_LAZY
};

PRBool
RZInstallMutationObserverShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZMutationObserverShimDescriptor);
}
