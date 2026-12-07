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

/* RetroZilla (card 157): HTMLElement.innerText shim.
   Gecko 1.8.1 has no innerText, so body.innerText threw "has no
   properties" (found by card 121 triage).  This shim defines an
   innerText accessor pair on HTMLElement.prototype:
     - getter: approximation of the rendered text.  Text nodes are
       collected in document order, <br> and block-level boundaries
       become newlines, and elements that are not rendered
       (display:none, or visibility:hidden/collapse) are skipped.
     - setter: replaces all children with a single text node holding
       the stringified value (null/undefined become the empty string).
   Strict ES3 / JS 1.8 syntax (__defineGetter__/__defineSetter__, no
   ES5 Object.defineProperty) so SpiderMonkey 1.7 evaluates it. */
/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kInnerTextShimChunks[] = {
  "(function(win){\n",
  "  if (!win) return;\n",
  "  var proto = null;\n",
  "  if (win.HTMLElement && win.HTMLElement.prototype) {\n",
  "    proto = win.HTMLElement.prototype;\n",
  "  }\n",
  "  if (!proto || proto.__rzInnerText) return;\n",
  "  proto.__rzInnerText = true;\n",
  "  var blockTags = {\n",
  "    address:1, article:1, aside:1, blockquote:1, body:1, dd:1, div:1,\n",
  "    dl:1, dt:1, fieldset:1, figcaption:1, figure:1, footer:1, form:1,\n",
  "    h1:1, h2:1, h3:1, h4:1, h5:1, h6:1, header:1, hr:1, html:1, li:1,\n",
  "    main:1, nav:1, ol:1, p:1, pre:1, section:1, table:1, tbody:1,\n",
  "    td:1, tfoot:1, th:1, thead:1, tr:1, ul:1\n",
  "  };\n",
  "  function tagOf(el){\n",
  "    try { return el.tagName ? String(el.tagName).toLowerCase() : ''; }\n",
  "    catch (e) { return ''; }\n",
  "  }\n",
  "  function computedStyle(el){\n",
  "    try {\n",
  "      if (win.getComputedStyle) {\n",
  "        var cs = win.getComputedStyle(el, null);\n",
  "        if (cs) return cs;\n",
  "      }\n",
  "    } catch (e1) {}\n",
  "    return null;\n",
  "  }\n",
  "  function displayOf(el){\n",
  "    var cs = computedStyle(el);\n",
  "    if (cs && cs.display) return String(cs.display);\n",
  "    try {\n",
  "      if (el.style && el.style.display) return String(el.style.display);\n",
  "    } catch (e2) {}\n",
  "    if (blockTags[tagOf(el)]) return 'block';\n",
  "    return 'inline';\n",
  "  }\n",
  "  function isRendered(el){\n",
  "    if (displayOf(el) === 'none') return false;\n",
  "    var cs = computedStyle(el);\n",
  "    if (cs && cs.visibility) {\n",
  "      var v = String(cs.visibility);\n",
  "      if (v === 'hidden' || v === 'collapse') return false;\n",
  "    }\n",
  "    return true;\n",
  "  }\n",
  "  function isBlock(el){\n",
  "    var d = displayOf(el);\n",
  "    return d === 'block' || d === 'list-item' || d === 'table' ||\n",
  "      d === 'table-row' || d === 'table-cell' || d === 'table-row-group' ||\n",
  "      d === 'table-header-group' || d === 'table-footer-group' ||\n",
  "      d === 'flex' || d === 'grid';\n",
  "  }\n",
  "  function collect(node, out){\n",
  "    var c = node.firstChild;\n",
  "    while (c) {\n",
  "      var nt = c.nodeType;\n",
  "      if (nt === 3 || nt === 4) {\n",
  "        if (c.data) out.push(c.data);\n",
  "      } else if (nt === 1) {\n",
  "        var tag = tagOf(c);\n",
  "        if (tag === 'br') {\n",
  "          out.push('\\n');\n",
  "        } else if (isRendered(c)) {\n",
  "          var blk = isBlock(c);\n",
  "          if (blk) out.push('\\n');\n",
  "          collect(c, out);\n",
  "          if (blk) out.push('\\n');\n",
  "        }\n",
  "      }\n",
  "      c = c.nextSibling;\n",
  "    }\n",
  "  }\n",
  "  function renderText(el){\n",
  "    var out = [];\n",
  "    collect(el, out);\n",
  "    var s = out.join('');\n",
  "    s = s.replace(/\\n{2,}/g, '\\n');\n",
  "    s = s.replace(/^\\n+/, '');\n",
  "    s = s.replace(/\\n+$/, '');\n",
  "    return s;\n",
  "  }\n",
  "  proto.__defineGetter__('innerText', function(){\n",
  "    return renderText(this);\n",
  "  });\n",
  "  proto.__defineSetter__('innerText', function(v){\n",
  "    var s = (v === null || v === undefined) ? '' : String(v);\n",
  "    while (this.firstChild) this.removeChild(this.firstChild);\n",
  "    this.appendChild(this.ownerDocument.createTextNode(s));\n",
  "  });\n",
  "})(this);\n",
};

const RZShimDescriptor gRZInnerTextShimDescriptor = {
  "rz-dom-innertext-shim",
  "rz-dom-innertext-shim",
  kInnerTextShimChunks,
  NS_ARRAY_LENGTH(kInnerTextShimChunks),
  nsnull,
  0,
  0
};

PRBool RZInstallInnerTextShim(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZInnerTextShimDescriptor);
}
