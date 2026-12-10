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

/* RetroZilla (card 154): DOM M1 compat gap sweep.  Installs the widely used
   spec-level DOM/Web APIs that post-M1 site scoreboards surfaced as missing:
   Element.children, Element.closest, Element.matches (with the
   msMatchesSelector / webkitMatchesSelector vendor fallbacks),
   Element.toggleAttribute, window.queueMicrotask, window.structuredClone,
   and the AbortSignal.timeout() static.
   Strict ES3 syntax for SpiderMonkey 1.7, and split across string literals
   strictly under VC6 SP5's 2,048-byte single string literal limit (C2026). */
/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kMiscShimChunks[] = {
  "(function(win) {\n",
  "  if (!win) return;\n",
  "  if (win.__rzDOMMiscInstalled) return;\n",
  "  win.__rzDOMMiscInstalled = true;\n",
  "  var doc = win.document;\n",
  "  var hasOwn = Object.prototype.hasOwnProperty;\n",
  "  function isArr(v) {\n",
  "    return Object.prototype.toString.call(v) === '[object Array]';\n",
  "  }\n",
  "  function tagOf(v) {\n",
  "    return Object.prototype.toString.call(v);\n",
  "  }\n",
  "  /* Spec-level matches(): test membership via querySelectorAll on the\n",
  "     parent so detached elements work too (temporarily reparent into a\n",
  "     scratch div, then restore).  Invalid selectors throw from qSA. */\n",
  "  function rzMatches(el, selector) {\n",
  "    var sel = String(selector);\n",
  "    var parent = el.parentNode;\n",
  "    var temp = null;\n",
  "    if (!parent || (parent.nodeType !== 1 && parent.nodeType !== 9)) {\n",
  "      temp = (el.ownerDocument || doc).createElement('div');\n",
  "      temp.appendChild(el);\n",
  "      parent = temp;\n",
  "    }\n",
  "    try {\n",
  "      var list = parent.querySelectorAll(sel);\n",
  "      for (var i = 0; i < list.length; i++) {\n",
  "        if (list[i] === el) return true;\n",
  "      }\n",
  "      return false;\n",
  "    } finally {\n",
  "      if (temp) temp.removeChild(el);\n",
  "    }\n",
  "  }\n",
  "  /* Live HTMLCollection-style view of the element children: rebuilt on\n",
  "     every access so it always reflects the current childNodes. */\n",
  "  function rzChildren(el) {\n",
  "    var kids = [];\n",
  "    var nodes = el.childNodes;\n",
  "    var i;\n",
  "    for (i = 0; i < nodes.length; i++) {\n",
  "      if (nodes[i].nodeType === 1) kids.push(nodes[i]);\n",
  "    }\n",
  "    var col = {};\n",
  "    col.length = kids.length;\n",
  "    for (i = 0; i < kids.length; i++) col[i] = kids[i];\n",
  "    col.item = function(idx) {\n",
  "      return (idx >= 0 && idx < kids.length) ? kids[idx] : null;\n",
  "    };\n",
  "    return col;\n",
  "  }\n",
  "  if (win.Element && win.Element.prototype) {\n",
  "    var ep = win.Element.prototype;\n",
  "    if (typeof ep.matches !== 'function') {\n",
  "      ep.matches = function(selector) { return rzMatches(this, selector); };\n",
  "    }\n",
  "    if (typeof ep.msMatchesSelector !== 'function') {\n",
  "      ep.msMatchesSelector = ep.matches;\n",
  "    }\n",
  "    if (typeof ep.webkitMatchesSelector !== 'function') {\n",
  "      ep.webkitMatchesSelector = ep.matches;\n",
  "    }\n",
  "    if (typeof ep.mozMatchesSelector !== 'function') {\n",
  "      ep.mozMatchesSelector = ep.matches;\n",
  "    }\n",
  "    if (typeof ep.closest !== 'function') {\n",
  "      ep.closest = function(selector) {\n",
  "        var cur = this;\n",
  "        while (cur && cur.nodeType === 1) {\n",
  "          if (rzMatches(cur, selector)) return cur;\n",
  "          cur = cur.parentNode;\n",
  "        }\n",
  "        return null;\n",
  "      };\n",
  "    }\n",
  "    if (ep.__defineGetter__ &&\n",
  "        (!ep.__lookupGetter__ || !ep.__lookupGetter__('children'))) {\n",
  "      ep.__defineGetter__('children', function() { return rzChildren(this); });\n",
  "    }\n",
  "    if (typeof ep.toggleAttribute !== 'function') {\n",
  "      ep.toggleAttribute = function(name, force) {\n",
  "        var n = String(name);\n",
  "        if (n === '') {\n",
  "          throw new Error('InvalidCharacterError: empty attribute name');\n",
  "        }\n",
  "        var has = this.hasAttribute(n);\n",
  "        if (typeof force === 'undefined') {\n",
  "          if (has) this.removeAttribute(n);\n",
  "          else this.setAttribute(n, '');\n",
  "          return !has;\n",
  "        }\n",
  "        if (force) {\n",
  "          if (!has) this.setAttribute(n, '');\n",
  "          return true;\n",
  "        }\n",
  "        if (has) this.removeAttribute(n);\n",
  "        return false;\n",
  "      };\n",
  "    }\n",
  "  }\n",
  "  /* queueMicrotask: no microtask queue in this engine, so fall back to a\n",
  "     zero-delay macrotask; still strictly asynchronous. */\n",
  "  if (typeof win.queueMicrotask !== 'function') {\n",
  "    win.queueMicrotask = function(cb) {\n",
  "      if (typeof cb !== 'function') {\n",
  "        throw new Error('TypeError: queueMicrotask requires a function');\n",
  "      }\n",
  "      win.setTimeout(function() { cb.call(win); }, 0);\n",
  "    };\n",
  "  }\n",
  "  /* structuredClone: deep clone of primitives, Date, RegExp, Array and\n",
  "     plain objects; cycle-safe via a seen/clones memo pair.  Functions\n",
  "     and DOM nodes throw a DataCloneError. */\n",
  "  function rzClone(v, seen, clones) {\n",
  "    if (v === null) return null;\n",
  "    var t = tagOf(v);\n",
  "    /* Old SpiderMonkey reports typeof regexp as 'function', so classify\n",
  "       by Object.prototype.toString, not by typeof, before anything else. */\n",
  "    if (typeof v !== 'object' && typeof v !== 'function') return v;\n",
  "    if (t === '[object Function]' ||\n",
  "        (typeof v === 'function' && t !== '[object RegExp]')) {\n",
  "      throw new Error('DataCloneError: functions cannot be cloned');\n",
  "    }\n",
  "    var i;\n",
  "    for (i = 0; i < seen.length; i++) {\n",
  "      if (seen[i] === v) return clones[i];\n",
  "    }\n",
  "    if (t === '[object Date]') {\n",
  "      var d = new win.Date(v.getTime());\n",
  "      seen.push(v); clones.push(d);\n",
  "      return d;\n",
  "    }\n",
  "    if (t === '[object RegExp]') {\n",
  "      var flags = '';\n",
  "      if (v.global) flags += 'g';\n",
  "      if (v.ignoreCase) flags += 'i';\n",
  "      if (v.multiline) flags += 'm';\n",
  "      var r = new win.RegExp(v.source, flags);\n",
  "      seen.push(v); clones.push(r);\n",
  "      return r;\n",
  "    }\n",
  "    if (t === '[object Array]') {\n",
  "      var a = [];\n",
  "      seen.push(v); clones.push(a);\n",
  "      for (i = 0; i < v.length; i++) a[i] = rzClone(v[i], seen, clones);\n",
  "      return a;\n",
  "    }\n",
  "    if (t !== '[object Object]' || v.nodeType) {\n",
  "      throw new Error('DataCloneError: host objects and DOM nodes cannot be cloned');\n",
  "    }\n",
  "    var o = {};\n",
  "    seen.push(v); clones.push(o);\n",
  "    for (var k in v) {\n",
  "      if (hasOwn.call(v, k)) o[k] = rzClone(v[k], seen, clones);\n",
  "    }\n",
  "    return o;\n",
  "  }\n",
  "  if (typeof win.structuredClone !== 'function') {\n",
  "    win.structuredClone = function(value) {\n",
  "      return rzClone(value, [], []);\n",
  "    };\n",
  "  }\n",
  "  /* AbortSignal.timeout(ms): static returning a signal that aborts after\n",
  "     the given delay via the existing AbortController shim. */\n",
  "  if (win.AbortSignal && win.AbortController &&\n",
  "      typeof win.AbortSignal.timeout !== 'function') {\n",
  "    win.AbortSignal.timeout = function(ms) {\n",
  "      var controller = new win.AbortController();\n",
  "      var delay = Number(ms);\n",
  "      if (isNaN(delay) || delay < 0) delay = 0;\n",
  "      win.setTimeout(function() { controller.abort(); }, delay);\n",
  "      return controller.signal;\n",
  "    };\n",
  "  }\n",
  "})(this);\n",
};

const RZShimDescriptor gRZDOMMiscShimDescriptor = {
  "rz-dom-misc-shim",
  "rz-dom-misc-shim",
  kMiscShimChunks,
  NS_ARRAY_LENGTH(kMiscShimChunks),
  nsnull,
  0,
  0
};

PRBool RZInstallDOMMiscShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZDOMMiscShimDescriptor);
}

static const char* const kCSSShimChunks[] = {
  "(function(win) {\n",
  "  if (!win) return;\n",
  "  if (!win.CSS) win.CSS = {};\n",
  "  if (typeof win.CSS.supports === 'function') return;\n",
  "  var scratch = null;\n",
  "  win.CSS.supports = function(propOrCond, val) {\n",
  "    var doc = win.document;\n",
  "    if (!doc) return false;\n",
  "    if (arguments.length >= 2) {\n",
  "      var p = String(propOrCond);\n",
  "      var v = String(val);\n",
  "      if (/!\\s*important/i.test(v)) return false;\n",
  "      if (p.indexOf('--') === 0) return v.length > 0;\n",
  "      if (!scratch) scratch = doc.createElement('div');\n",
  "      var s = scratch.style;\n",
  "      s.cssText = '';\n",
  "      try { s.setProperty(p, v, ''); } catch (e) { return false; }\n",
  "      return s.length > 0;\n",
  "    }\n",
  "    var cond = String(propOrCond);\n",
  "    var parent = doc.head || doc.documentElement;\n",
  "    if (!parent) return false;\n",
  "    var st = doc.createElement('style');\n",
  "    st.textContent = '@supports ' + cond + ' { #__rz_sup { color: red; } }';\n",
  "    parent.appendChild(st);\n",
  "    var ok = !!(st.sheet && st.sheet.cssRules && st.sheet.cssRules.length > 0);\n",
  "    parent.removeChild(st);\n",
  "    return ok;\n",
  "  };\n",
  "})(this);\n"
};

static const char* const kCSSShimGlobals[] = { "CSS", nsnull };

const RZShimDescriptor gRZCSSShimDescriptor = {
  "rz-dom-css-shim",
  "rz-dom-css-shim",
  kCSSShimChunks,
  NS_ARRAY_LENGTH(kCSSShimChunks),
  kCSSShimGlobals,
  NS_ARRAY_LENGTH(kCSSShimGlobals) - 1,
  0
};

PRBool RZInstallCSSShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZCSSShimDescriptor);
}
