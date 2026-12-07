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

#include "nsDOMURL.h"
#include "nsRZShimRegistry.h"
#include "jsapi.h"

class nsGlobalWindow;

/* RetroZilla (card 050): built-in URL / URLSearchParams implementation.
   Self-contained ES5-era JS (JS 1.8 compatible: no let/const/arrow).
   URL parsing/resolution follows RFC 3986 section 5 (simplified merge);
   URLSearchParams implements the standard query-param API with
   percent-encoding. */


/* RetroZilla (card 192): JS source chunks, each strictly under the
   VC6 2,048-byte single string literal limit (target <= 1,800 bytes). */
static const char* const kURLBuiltinsJSChunks[] = {
  "if (typeof this.URL === 'undefined') {\n",
  "(function(g) {\n",
  "  function _enc(s) {\n",
  "    return encodeURIComponent(s).replace(/%20/g, '+');\n",
  "  }\n",
  "  function _dec(s) {\n",
  "    try { return decodeURIComponent(s.replace(/\\+/g, ' ')); } catch (e) { return s; }\n",
  "  }\n",
  "  /* RFC 3986 section 5.2.4 remove_dot_segments */\n",
  "  function _removeDotSegments(path) {\n",
  "    var out = '';\n",
  "    while (path.length > 0) {\n",
  "      if (path.substring(0, 3) === '../') path = path.substring(3);\n",
  "      else if (path.substring(0, 2) === './') path = path.substring(2);\n",
  "      else if (path.substring(0, 3) === '/./') path = '/' + path.substring(3);\n",
  "      else if (path === '/.') path = '/';\n",
  "      else if (path.substring(0, 4) === '/../') { path = '/' + path.substring(4); var c = out.lastIndexOf('/'); out = c >= 0 ? out.substring(0, c) : ''; }\n",
  "      else if (path === '/..') { path = '/'; var c2 = out.lastIndexOf('/'); out = c2 >= 0 ? out.substring(0, c2) : ''; }\n",
  "      else if (path === '.' || path === '..') path = '';\n",
  "      else { var s = path.indexOf('/', 1); if (s < 0) { out += path; path = ''; } else { out += path.substring(0, s); path = path.substring(s); } }\n",
  "    }\n",
  "    return out;\n",
  "  }\n",
  "  function URLSearchParams(init, owner) {\n",
  "    if (!(this instanceof URLSearchParams)) throw new TypeError('URLSearchParams constructor requires new');\n",
  "    this._pairs = [];\n",
  "    this._owner = owner || null;\n",
  "    if (init == null) return;\n",
  "    if (typeof init === 'string') {\n",
  "      var q = init.charAt(0) === '?' ? init.substring(1) : init;\n",
  "      if (q.length === 0) return;\n",
  "      var parts = q.split('&');\n",
  "      for (var i = 0; i < parts.length; i++) {\n",
  "        if (parts[i].length === 0) continue;\n",
  "        var eq = parts[i].indexOf('=');\n",
  "        if (eq < 0) this._pairs.push([_dec(parts[i]), '']);\n",
  "        else this._pairs.push([_dec(parts[i].substring(0, eq)), _dec(parts[i].substring(eq + 1))]);\n",
  "      }\n",
  "    } else if (typeof init.length === 'number') {\n",
  "      for (var j = 0; j < init.length; j++) {\n",
  "        var p = init[j];\n",
  "        if (p && p.length >= 2) this._pairs.push([String(p[0]), String(p[1])]);\n",
  "      }\n",
  "    } else {\n",
  "      for (var k in init) {\n",
  "        if (Object.prototype.hasOwnProperty.call(init, k)) this._pairs.push([k, String(init[k])]);\n",
  "      }\n",
  "    }\n",
  "  }\n",
  "  URLSearchParams.prototype.get = function(n) {\n",
  "    n = String(n);\n",
  "    for (var i = 0; i < this._pairs.length; i++) if (this._pairs[i][0] === n) return this._pairs[i][1];\n",
  "    return null;\n",
  "  };\n",
  "  URLSearchParams.prototype.getAll = function(n) {\n",
  "    n = String(n); var r = [];\n",
  "    for (var i = 0; i < this._pairs.length; i++) if (this._pairs[i][0] === n) r.push(this._pairs[i][1]);\n",
  "    return r;\n",
  "  };\n",
  "  URLSearchParams.prototype.has = function(n) {\n",
  "    n = String(n);\n",
  "    for (var i = 0; i < this._pairs.length; i++) if (this._pairs[i][0] === n) return true;\n",
  "    return false;\n",
  "  };\n",
  "  URLSearchParams.prototype.set = function(n, v) {\n",
  "    n = String(n); v = String(v);\n",
  "    var found = false;\n",
  "    for (var i = 0; i < this._pairs.length; i++) {\n",
  "      if (this._pairs[i][0] === n) { if (!found) { this._pairs[i][1] = v; found = true; } else { this._pairs.splice(i, 1); i--; } }\n",
  "    }\n",
  "    if (!found) this._pairs.push([n, v]);\n",
  "    this._sync();\n",
  "  };\n",
  "  URLSearchParams.prototype.append = function(n, v) {\n",
  "    this._pairs.push([String(n), String(v)]);\n",
  "    this._sync();\n",
  "  };\n",
  "  URLSearchParams.prototype.delete = function(n) {\n",
  "    n = String(n);\n",
  "    for (var i = this._pairs.length - 1; i >= 0; i--) if (this._pairs[i][0] === n) this._pairs.splice(i, 1);\n",
  "    this._sync();\n",
  "  };\n",
  "  URLSearchParams.prototype.toString = function() {\n",
  "    var s = '';\n",
  "    for (var i = 0; i < this._pairs.length; i++) {\n",
  "      if (i > 0) s += '&';\n",
  "      s += _enc(this._pairs[i][0]) + '=' + _enc(this._pairs[i][1]);\n",
  "    }\n",
  "    return s;\n",
  "  };\n",
  "  URLSearchParams.prototype._sync = function() {\n",
  "    if (this._owner) this._owner.search = this.toString();\n",
  "  };\n",
  "  function URL(url, base) {\n",
  "    if (!(this instanceof URL)) throw new TypeError('URL constructor requires new');\n",
  "    this._scheme = ''; this._host = ''; this._port = ''; this._path = ''; this._query = ''; this._frag = '';\n",
  "    this._parse(String(url), base == null ? null : String(base));\n",
  "  }\n",
  "  URL.prototype._parse = function(url, base) {\n",
  "    var b = null;\n",
  "    if (base) { b = new URL(base); }\n",
  "    var rest = url;\n",
  "    var m = /^([A-Za-z][A-Za-z0-9+.-]*):/.exec(rest);\n",
  "    if (m) {\n",
  "      this._scheme = m[1].toLowerCase();\n",
  "      rest = rest.substring(m[0].length);\n",
  "    } else if (b) {\n",
  "      this._scheme = b._scheme;\n",
  "    } else {\n",
  "      throw new TypeError('Invalid URL: ' + url);\n",
  "    }\n",
  "    var auth = '';\n",
  "    if (rest.substring(0, 2) === '//') {\n",
  "      rest = rest.substring(2);\n",
  "      var slash = rest.search(/[\\/?#]/);\n",
  "      if (slash < 0) { auth = rest; rest = ''; } else { auth = rest.substring(0, slash); rest = rest.substring(slash); }\n",
  "      var at = auth.lastIndexOf('@');\n",
  "      if (at >= 0) auth = auth.substring(at + 1);\n",
  "      var colon = auth.indexOf(':');\n",
  "      if (colon >= 0) { this._host = auth.substring(0, colon); this._port = auth.substring(colon + 1); }\n",
  "      else this._host = auth;\n",
  "    } else if (b && rest.length > 0 && rest.charAt(0) !== '/' ) {\n",
  "      auth = b._host ? (b._host + (b._port ? ':' + b._port : '')) : '';\n",
  "    } else if (b) {\n",
  "      auth = b._host ? (b._host + (b._port ? ':' + b._port : '')) : '';\n",
  "    }\n",
  "    if (!m && b) { this._host = b._host; this._port = b._port; }\n",
  "    if (m && auth) { this._host = this._host; }\n",
  "    if (auth && m) { /* already set above */ }\n",
  "    if (b && !m && rest.length === 0) { this._path = b._path; this._query = b._query; }\n",
  "    var hash = rest.indexOf('#');\n",
  "    if (hash >= 0) { this._frag = rest.substring(hash + 1); rest = rest.substring(0, hash); }\n",
  "    var q = rest.indexOf('?');\n",
  "    if (q >= 0) { this._query = rest.substring(q + 1); rest = rest.substring(0, q); }\n",
  "    if (rest.length > 0) {\n",
  "      if (rest.charAt(0) === '/') this._path = rest;\n",
  "      else if (b && this._path === '') { var bp = b._path || '/'; var cut = bp.lastIndexOf('/'); this._path = bp.substring(0, cut + 1) + rest; }\n",
  "      else this._path = rest;\n",
  "    } else if (b && !m) { this._path = b._path; }\n",
  "    this._path = _removeDotSegments(this._path);\n",
  "    if (this._host) this._host = this._host.toLowerCase();\n",
  "  };\n",
  "  URL.prototype.toString = function() { return this.href; };\n",
  "  URL.prototype._recompute = function() {\n",
  "    var s = this._scheme + ':';\n",
  "    if (this._host) s += '//' + this._host + (this._port ? ':' + this._port : '');\n",
  "    s += this._path || (this._host ? '' : '/');\n",
  "    if (this._query) s += '?' + this._query;\n",
  "    if (this._frag) s += '#' + this._frag;\n",
  "    return s;\n",
  "  };\n",
  "  URL.prototype.__defineGetter__('href', function() { return this._recompute(); });\n",
  "  URL.prototype.__defineSetter__('href', function(v) { this._parse(String(v), null); });\n",
  "  URL.prototype.__defineGetter__('protocol', function() { return this._scheme + ':'; });\n",
  "  URL.prototype.__defineSetter__('protocol', function(v) { this._scheme = String(v).replace(/:$/, '').toLowerCase(); });\n",
  "  URL.prototype.__defineGetter__('host', function() { return this._host + (this._port ? ':' + this._port : ''); });\n",
  "  URL.prototype.__defineSetter__('host', function(v) { v = String(v); var c = v.indexOf(':'); if (c >= 0) { this._host = v.substring(0, c); this._port = v.substring(c + 1); } else { this._host = v; this._port = ''; } });\n",
  "  URL.prototype.__defineGetter__('hostname', function() { return this._host; });\n",
  "  URL.prototype.__defineSetter__('hostname', function(v) { this._host = String(v).toLowerCase(); });\n",
  "  URL.prototype.__defineGetter__('port', function() { return this._port; });\n",
  "  URL.prototype.__defineSetter__('port', function(v) { this._port = String(v); });\n",
  "  URL.prototype.__defineGetter__('pathname', function() { return this._path || '/'; });\n",
  "  URL.prototype.__defineSetter__('pathname', function(v) { this._path = String(v); });\n",
  "  URL.prototype.__defineGetter__('search', function() { return this._query ? '?' + this._query : ''; });\n",
  "  URL.prototype.__defineSetter__('search', function(v) { v = String(v); this._query = v.charAt(0) === '?' ? v.substring(1) : v; if (this._query === '') this._query = ''; });\n",
  "  URL.prototype.__defineGetter__('hash', function() { return this._frag ? '#' + this._frag : ''; });\n",
  "  URL.prototype.__defineSetter__('hash', function(v) { v = String(v); this._frag = v.charAt(0) === '#' ? v.substring(1) : v; });\n",
  "  URL.prototype.__defineGetter__('origin', function() { return this._host ? (this._scheme + '://' + this._host + (this._port ? ':' + this._port : '')) : 'null'; });\n",
  "  URL.prototype.__defineGetter__('searchParams', function() { return new URLSearchParams(this._query, this); });\n",
  "  g.URL = URL;\n",
  "  g.URLSearchParams = URLSearchParams;\n",
  "})(this);\n",
  "}\n",
};

static const char* const kRZURLShimDGlobals[] = {
  "URL",
  "URLSearchParams",
  nsnull
};

const RZShimDescriptor gRZURLShimDescriptor = {
  "rz-dom-url",
  "rz-dom-url",
  kURLBuiltinsJSChunks,
  NS_ARRAY_LENGTH(kURLBuiltinsJSChunks),
  kRZURLShimDGlobals,
  NS_ARRAY_LENGTH(kRZURLShimDGlobals) - 1,
  RZ_SHIM_FLAG_LAZY
};

PRBool
nsDOMURL::InstallBuiltins(nsGlobalWindow* aWin, JSObject* aGlobal)
{
  return RZRunShimDescriptor(aWin, aGlobal, &gRZURLShimDescriptor);
}
