/* -*- Mode: C; tab-width: 8; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * ***** BEGIN LICENSE BLOCK *****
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
 * The Original Code is Mozilla Communicator client code, released
 * March 31, 1998.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 1998
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the MPL, indicate your decision by deleting the
 * provisions above and replace them with the notice and other provisions
 * required by the GPL or the LGPL. If you do not delete the provisions
 * above, a recipient may use your version of this file under the terms of
 * any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef jslazy_h___
#define jslazy_h___
/*
 * RetroZilla (card 198): lazy parsing of inner function bodies.
 *
 * Inner functions (depth >= 1) with bodies of at least RZ_LAZY_MIN_BODY
 * chars are not parsed eagerly.  Instead a fast brace-balanced pre-scanner
 * (js_SkipFunctionBody) finds the end of the body, a JSLazyScript records
 * the body slice inside a shared, refcounted JSScriptSource copy of the
 * compilation unit, and the body is compiled on first call by
 * js_DelazifyFunction.  Strict C89.
 */
#include "jspubtd.h"
#include "jsscan.h"
#include "jsfun.h"

JS_BEGIN_EXTERN_C

typedef struct JSScriptSource JSScriptSource;
typedef struct JSLazyScript JSLazyScript;

/* Minimum body length (chars between the braces) for lazy parsing. */
#define RZ_LAZY_MIN_BODY 128

/* Maximum template-literal nesting the pre-scanner tolerates. */
#define RZ_LAZY_MAX_NEST 64

/*
 * Refcounted copy of one compilation unit's source text, shared by all lazy
 * inner functions of that unit.  The text is deflated to Latin-1 (uint8)
 * when every character is <= 0xFF, halving source retention RAM, otherwise
 * kept as jschar.  Freed when the last reference (compilation stack entry or
 * lazy function) goes away.
 */
struct JSScriptSource {
    uint32      refcount;
    uint32      length;         /* number of characters in text */
    JSBool      latin1;         /* text.u8 is deflated Latin-1 if set */
    char       *filename;       /* owned copy of ts->filename, or NULL */
    union {
        uint8   *u8;            /* latin1 ? deflated bytes : NULL */
        jschar  *u16;           /* latin1 ? NULL : jschar copy */
    } text;
};

/*
 * A not-yet-parsed function body: the slice [start, end) of a JSScriptSource
 * between (but excluding) the surrounding braces.
 */
struct JSLazyScript {
    JSScriptSource *source;    /* holds one reference */
    uint32      start;          /* offset of first char after '{' */
    uint32      end;            /* offset of the closing '}' */
    uintN       lineno;         /* line number of the opening '{' */
    uint32      options;        /* JSOPTION_STRICT/WERROR at parse time */
};

/* Word flags returned by js_SkipFunctionBody in *flagsp. */
#define RZ_SKIP_WORD_EVAL   0x01    /* body mentions eval (direct call risk) */
#define RZ_SKIP_WORD_WITH   0x02    /* body uses with */
#define RZ_SKIP_WORD_YIELD  0x04    /* body mentions yield */
#define RZ_SKIP_WORD_AWAIT  0x08    /* body mentions await */
#define RZ_SKIP_IIFE        0x10    /* body is immediately invoked: (...)(...) */

/*
 * Brace-balanced pre-scanner.  Scans src[bodyStart..srclen) starting one
 * char after the opening '{' (brace depth 1).  On success returns JS_TRUE
 * with *endp one past the matching '}', *nlinesp the number of line
 * terminators in [bodyStart, *endp), and *flagsp word/IIFE flags.  Handles
 * comments, quoted strings, template literals (with ${...} nesting), and
 * regex literals vs division via an operand-mode heuristic (regex is tried
 * first when an operand is expected, with division fallback on an
 * unterminated regex).  Returns JS_FALSE when the body cannot be skipped
 * safely; the caller then parses eagerly.
 */
extern JSBool
js_SkipFunctionBody(const jschar *src, uint32 srclen, uint32 bodyStart,
                    uint32 *endp, uintN *nlinesp, uint32 *flagsp);

/* Option gate (javascript.options.lazy_parse, default enabled). */
extern JSBool
jslazy_Enabled(JSContext *cx);

extern void
jslazy_SetEnabled(JSContext *cx, JSBool enabled);

/*
 * Compilation-unit source registry: jslazy_BeginCompile must bracket every
 * top-level js_ParseTokenStream/js_CompileTokenStream call that may engage
 * lazy parsing; jslazy_EndCompile releases the stack reference.
 */
extern JSBool
jslazy_BeginCompile(JSContext *cx, JSTokenStream *ts);

extern void
jslazy_EndCompile(JSContext *cx, JSTokenStream *ts);

extern JSScriptSource *
jslazy_FindSource(JSTokenStream *ts);

/* May FunctionDefEx skip this body?  bailFlags are TCF_FUN_IS_GENERATOR etc. */
extern JSBool
jslazy_CanSkip(JSContext *cx, JSTokenStream *ts, JSBool inFunction,
               JSBool inForLet, uint16 bailFlags);

/*
 * Try to skip the current function body (current token must be the opening
 * '{').  On success returns a new JSLazyScript and repositions ts so the
 * next scanned token is the closing '}'; returns NULL to parse eagerly.
 */
extern JSLazyScript *
jslazy_SkipFunctionBody(JSContext *cx, JSTokenStream *ts, uint32 options);

/* fun -> JSLazyScript registry (jslazy.c hash table). */
extern JSBool
jslazy_RegisterFunction(JSContext *cx, JSFunction *fun, JSLazyScript *lazy);

extern void
jslazy_FinalizeFunction(JSContext *cx, JSFunction *fun);

/* Compile a lazy function's body on first use; installs fun->u.i.script. */
extern JSBool
js_DelazifyFunction(JSContext *cx, JSFunction *fun);

JS_END_EXTERN_C

#endif /* jslazy_h___ */
