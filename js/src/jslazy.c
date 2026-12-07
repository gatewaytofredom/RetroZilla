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

/*
 * RetroZilla (card 198): lazy parsing of inner function bodies.
 *
 * Strict C89.  See jslazy.h for the data structures.  The pre-scanner
 * (js_SkipFunctionBody) is a brace-balanced raw-source scanner; the fun ->
 * JSLazyScript registry is a pointer-keyed open-addressing hash table; the
 * compilation-unit source registry is a small ts-keyed stack.
 */
#include <stdlib.h>
#include <string.h>
#include "jsstddef.h"
#include "jsapi.h"
#include "jscntxt.h"
#include "jsprvtd.h"
#include "jsscan.h"
#include "jsparse.h"
#include "jsscript.h"
#include "jsfun.h"
#include "jslazy.h"

/*
 * Option gate.  javascript.options.lazy_parse defaults to true; embedders
 * can turn lazy parsing off for A/B benchmarking by setting the private
 * RZ_JSOPTION_LAZY_PARSE_OFF bit via JS_SetOptions (the public option-string
 * table lives outside this card's file ownership), or by exporting
 * RZ_LAZY_PARSE=0 in the environment.
 */
#define RZ_JSOPTION_LAZY_PARSE_OFF  JS_BIT(30)

/* Option bits that must be replayed when a body is delazified. */
#define RZ_LAZY_OPT_MASK (JSOPTION_STRICT | JSOPTION_WERROR)

static int jslazy_env_state = -1;   /* -1 = unchecked, 0 = on, 1 = off */

JSBool
jslazy_Enabled(JSContext *cx)
{
    const char *env;

    if (jslazy_env_state < 0) {
        jslazy_env_state = 0;
        env = getenv("RZ_LAZY_PARSE");
        if (env && (strcmp(env, "0") == 0 || strcmp(env, "false") == 0))
            jslazy_env_state = 1;
    }
    if (jslazy_env_state)
        return JS_FALSE;
    return (cx->options & RZ_JSOPTION_LAZY_PARSE_OFF) == 0;
}

void
jslazy_SetEnabled(JSContext *cx, JSBool enabled)
{
    if (enabled)
        cx->options &= ~RZ_JSOPTION_LAZY_PARSE_OFF;
    else
        cx->options |= RZ_JSOPTION_LAZY_PARSE_OFF;
}

/* ------------------------------------------------------------------ */
/* JSScriptSource                                                      */

static void
jslazy_ReleaseSource(JSContext *cx, JSScriptSource *src)
{
    if (!src)
        return;
    if (--src->refcount != 0)
        return;
    if (src->latin1)
        JS_free(cx, src->text.u8);
    else
        JS_free(cx, src->text.u16);
    if (src->filename)
        JS_free(cx, src->filename);
    JS_free(cx, src);
}

/* ------------------------------------------------------------------ */
/* Compilation-unit source registry (ts-keyed stack)                   */

#define RZ_LAZY_MAX_COMPILES 8

static struct {
    JSTokenStream  *ts;
    JSScriptSource *source;
} jslazy_compiles[RZ_LAZY_MAX_COMPILES];

static int jslazy_ncompiles = 0;

JSScriptSource *
jslazy_FindSource(JSTokenStream *ts)
{
    int i;

    for (i = jslazy_ncompiles - 1; i >= 0; i--) {
        if (jslazy_compiles[i].ts == ts)
            return jslazy_compiles[i].source;
    }
    return NULL;
}

JSBool
jslazy_BeginCompile(JSContext *cx, JSTokenStream *ts)
{
    JSScriptSource *src;
    const jschar *base;
    uint32 i, len;
    JSBool latin1;

    if (!jslazy_Enabled(cx))
        return JS_TRUE;
    if (ts->file || !ts->userbuf.base)
        return JS_TRUE;            /* file streams: parse eagerly */
    if (jslazy_ncompiles >= RZ_LAZY_MAX_COMPILES)
        return JS_TRUE;            /* too deeply nested: parse eagerly */
    if (jslazy_FindSource(ts))
        return JS_TRUE;

    base = ts->userbuf.base;
    len = (uint32) (ts->userbuf.limit - ts->userbuf.base);
    latin1 = JS_TRUE;
    for (i = 0; i < len; i++) {
        if (base[i] > 0xFF) {
            latin1 = JS_FALSE;
            break;
        }
    }
    src = (JSScriptSource *) JS_malloc(cx, sizeof(JSScriptSource));
    if (!src) {
        JS_ReportOutOfMemory(cx);
        return JS_FALSE;
    }
    src->refcount = 1;              /* the compilation stack reference */
    src->length = len;
    src->latin1 = latin1;
    src->filename = NULL;
    if (ts->filename) {
        src->filename = JS_strdup(cx, ts->filename);
        if (!src->filename) {
            JS_free(cx, src);
            JS_ReportOutOfMemory(cx);
            return JS_FALSE;
        }
    }
    if (latin1) {
        src->text.u8 = (uint8 *) JS_malloc(cx, len ? len : 1);
        if (!src->text.u8) {
            JS_free(cx, src->filename);
            JS_free(cx, src);
            JS_ReportOutOfMemory(cx);
            return JS_FALSE;
        }
        for (i = 0; i < len; i++)
            src->text.u8[i] = (uint8) base[i];
    } else {
        src->text.u16 = (jschar *) JS_malloc(cx, (len ? len : 1) * sizeof(jschar));
        if (!src->text.u16) {
            JS_free(cx, src->filename);
            JS_free(cx, src);
            JS_ReportOutOfMemory(cx);
            return JS_FALSE;
        }
        if (len)
            memcpy(src->text.u16, base, len * sizeof(jschar));
    }
    jslazy_compiles[jslazy_ncompiles].ts = ts;
    jslazy_compiles[jslazy_ncompiles].source = src;
    jslazy_ncompiles++;
    return JS_TRUE;
}

void
jslazy_EndCompile(JSContext *cx, JSTokenStream *ts)
{
    int i;

    for (i = jslazy_ncompiles - 1; i >= 0; i--) {
        if (jslazy_compiles[i].ts == ts) {
            jslazy_ReleaseSource(cx, jslazy_compiles[i].source);
            for (; i < jslazy_ncompiles - 1; i++) {
                jslazy_compiles[i].ts = jslazy_compiles[i + 1].ts;
                jslazy_compiles[i].source = jslazy_compiles[i + 1].source;
            }
            jslazy_ncompiles--;
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/* fun -> JSLazyScript registry (open-addressing hash, linear probe)  */

static JSFunction  **jslazy_keys = NULL;
static JSLazyScript **jslazy_vals = NULL;
static uint32 jslazy_cap = 0;       /* power of two, or 0 when empty */
static uint32 jslazy_count = 0;

static uint32
jslazy_Hash(JSFunction *fun, uint32 cap)
{
    jsuword h;

    h = (jsuword) fun;
    h = (h >> 3) * (jsuword) 2654435761u;
    return (uint32) h & (cap - 1);
}

static JSBool
jslazy_Grow(JSContext *cx, uint32 newcap)
{
    JSFunction **nk;
    JSLazyScript **nv;
    uint32 i, h;

    nk = (JSFunction **) JS_malloc(cx, newcap * sizeof(JSFunction *));
    nv = (JSLazyScript **) JS_malloc(cx, newcap * sizeof(JSLazyScript *));
    if (!nk || !nv) {
        JS_free(cx, nk);
        JS_free(cx, nv);
        JS_ReportOutOfMemory(cx);
        return JS_FALSE;
    }
    for (i = 0; i < newcap; i++) {
        nk[i] = NULL;
        nv[i] = NULL;
    }
    for (i = 0; i < jslazy_cap; i++) {
        if (jslazy_keys[i]) {
            h = jslazy_Hash(jslazy_keys[i], newcap);
            while (nk[h])
                h = (h + 1) & (newcap - 1);
            nk[h] = jslazy_keys[i];
            nv[h] = jslazy_vals[i];
        }
    }
    JS_free(cx, jslazy_keys);
    JS_free(cx, jslazy_vals);
    jslazy_keys = nk;
    jslazy_vals = nv;
    jslazy_cap = newcap;
    return JS_TRUE;
}

static JSLazyScript *
jslazy_Lookup(JSFunction *fun)
{
    uint32 h, i;

    if (!jslazy_cap)
        return NULL;
    h = jslazy_Hash(fun, jslazy_cap);
    for (i = 0; i < jslazy_cap; i++) {
        if (!jslazy_keys[h])
            return NULL;
        if (jslazy_keys[h] == fun)
            return jslazy_vals[h];
        h = (h + 1) & (jslazy_cap - 1);
    }
    return NULL;
}

JSBool
jslazy_RegisterFunction(JSContext *cx, JSFunction *fun, JSLazyScript *lazy)
{
    uint32 h, i;

    if (jslazy_count * 10 >= jslazy_cap * 7) {
        if (!jslazy_Grow(cx, jslazy_cap ? jslazy_cap * 2 : 64))
            return JS_FALSE;
    }
    h = jslazy_Hash(fun, jslazy_cap);
    for (i = 0; i < jslazy_cap; i++) {
        if (!jslazy_keys[h]) {
            jslazy_keys[h] = fun;
            jslazy_vals[h] = lazy;
            jslazy_count++;
            return JS_TRUE;
        }
        if (jslazy_keys[h] == fun) {
            jslazy_vals[h] = lazy;  /* replace */
            return JS_TRUE;
        }
        h = (h + 1) & (jslazy_cap - 1);
    }
    JS_ReportOutOfMemory(cx);
    return JS_FALSE;
}

static JSLazyScript *
jslazy_Unregister(JSContext *cx, JSFunction *fun)
{
    uint32 h, i, j;
    JSLazyScript *lazy;

    if (!jslazy_cap)
        return NULL;
    h = jslazy_Hash(fun, jslazy_cap);
    for (i = 0; i < jslazy_cap; i++) {
        if (!jslazy_keys[h])
            return NULL;
        if (jslazy_keys[h] == fun)
            break;
        h = (h + 1) & (jslazy_cap - 1);
    }
    if (i >= jslazy_cap)
        return NULL;
    lazy = jslazy_vals[h];
    jslazy_keys[h] = NULL;
    jslazy_vals[h] = NULL;
    jslazy_count--;
    /* backward-shift deletion to keep probe chains intact */
    j = (h + 1) & (jslazy_cap - 1);
    while (jslazy_keys[j]) {
        uint32 k = jslazy_Hash(jslazy_keys[j], jslazy_cap);
        /* if k is not cyclically in (h, j], the entry can move to h */
        if ((j > h && (k <= h || k > j)) || (j < h && (k <= h && k > j))) {
            jslazy_keys[h] = jslazy_keys[j];
            jslazy_vals[h] = jslazy_vals[j];
            jslazy_keys[j] = NULL;
            jslazy_vals[j] = NULL;
            h = j;
        }
        j = (j + 1) & (jslazy_cap - 1);
    }
    return lazy;
}

static void
jslazy_FreeLazy(JSContext *cx, JSLazyScript *lazy)
{
    if (!lazy)
        return;
    jslazy_ReleaseSource(cx, lazy->source);
    JS_free(cx, lazy);
}

void
jslazy_FinalizeFunction(JSContext *cx, JSFunction *fun)
{
    JSLazyScript *lazy;

    if (!(fun->flags & JSFUN_LAZY))
        return;
    lazy = jslazy_Unregister(cx, fun);
    jslazy_FreeLazy(cx, lazy);
}

/* ------------------------------------------------------------------ */
/* Brace-balanced pre-scanner                                          */

#define RZ_M_CODE     0
#define RZ_M_TEMPLATE 1

static int
rz_IsIdentStart(jschar c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           c == '_' || c == '$' || c >= 0x80;
}

static int
rz_IsIdentPart(jschar c)
{
    return rz_IsIdentStart(c) || (c >= '0' && c <= '9');
}

static int
rz_IsLineTerm(jschar c)
{
    return c == '\n' || c == '\r' || c == 0x2028 || c == 0x2029;
}

static int
rz_IsSpace(jschar c)
{
    return c == ' ' || c == '\t' || c == '\f' || c == '\v' ||
           c == 0xA0 || c == 0xFEFF;
}

/* Keywords after which an operand (so a regex may follow) is expected. */
static const char * const rz_operand_keywords[] = {
    "await", "case", "class", "const", "continue", "debugger", "default",
    "delete", "do", "else", "export", "extends", "finally", "for",
    "function", "if", "import", "in", "instanceof", "let", "new", "of",
    "return", "super", "switch", "throw", "try", "typeof", "var", "void",
    "while", "with", "yield", NULL
};

static int
rz_WordOperand(const jschar *src, uint32 begin, uint32 end)
{
    char buf[24];
    uint32 i, len;
    int k;

    len = end - begin;
    if (len == 0 || len >= sizeof buf)
        return 0;               /* long identifier: operand just ended */
    for (i = 0; i < len; i++) {
        if (src[begin + i] > 0x7F)
            return 0;
        buf[i] = (char) src[begin + i];
    }
    buf[len] = '\0';
    for (k = 0; rz_operand_keywords[k]; k++) {
        if (strcmp(buf, rz_operand_keywords[k]) == 0)
            return 1;
    }
    return 0;
}

static uint32
rz_WordFlags(const jschar *src, uint32 begin, uint32 end)
{
    char buf[8];
    uint32 i, len;

    len = end - begin;
    if (len == 0 || len >= sizeof buf)
        return 0;
    for (i = 0; i < len; i++) {
        if (src[begin + i] > 0x7F)
            return 0;
        buf[i] = (char) src[begin + i];
    }
    buf[len] = '\0';
    if (strcmp(buf, "eval") == 0)
        return RZ_SKIP_WORD_EVAL;
    if (strcmp(buf, "with") == 0)
        return RZ_SKIP_WORD_WITH;
    if (strcmp(buf, "yield") == 0)
        return RZ_SKIP_WORD_YIELD;
    if (strcmp(buf, "await") == 0)
        return RZ_SKIP_WORD_AWAIT;
    return 0;
}

/* Skip a quoted string starting at src[i] (the quote).  JS_FALSE on
   unterminated (raw line terminator or EOF). */
static JSBool
rz_SkipString(const jschar *src, uint32 srclen, uint32 i, uint32 *nextp)
{
    jschar q;
    uint32 j;

    q = src[i];
    j = i + 1;
    while (j < srclen) {
        jschar c = src[j];
        if (c == '\\') {
            j += 2;
            continue;
        }
        if (c == q) {
            *nextp = j + 1;
            return JS_TRUE;
        }
        if (rz_IsLineTerm(c))
            return JS_FALSE;
        j++;
    }
    return JS_FALSE;
}

/* Skip a block comment starting at src[i] ('/','*'). */
static JSBool
rz_SkipBlockComment(const jschar *src, uint32 srclen, uint32 i,
                    uint32 *nextp, uintN *nlinesp)
{
    uint32 j;

    j = i + 2;
    while (j + 1 < srclen) {
        if (src[j] == '*' && src[j + 1] == '/') {
            *nextp = j + 2;
            return JS_TRUE;
        }
        if (rz_IsLineTerm(src[j])) {
            if (src[j] == '\r' && j + 1 < srclen && src[j + 1] == '\n')
                j++;
            (*nlinesp)++;
        }
        j++;
    }
    return JS_FALSE;
}

/* Skip a line comment starting at src[i].  The terminator itself is left
   for the main loop (which counts the line). */
static uint32
rz_SkipLineComment(const jschar *src, uint32 srclen, uint32 i)
{
    uint32 j;

    j = i + 2;
    while (j < srclen && !rz_IsLineTerm(src[j]))
        j++;
    return j;
}

/*
 * Try to scan a regex literal starting at src[i] (the '/').  On success
 * *nextp is one past the flags and JS_TRUE is returned; on an unterminated
 * regex (raw line terminator or EOF) JS_FALSE is returned so the caller can
 * fall back to treating the '/' as division.
 */
static JSBool
rz_SkipRegex(const jschar *src, uint32 srclen, uint32 i, uint32 *nextp)
{
    uint32 j;
    int inClass;

    j = i + 1;
    inClass = 0;
    while (j < srclen) {
        jschar c = src[j];
        if (rz_IsLineTerm(c))
            return JS_FALSE;
        if (c == '\\') {
            j += 2;
            continue;
        }
        if (c == '[')
            inClass = 1;
        else if (c == ']')
            inClass = 0;
        else if (c == '/' && !inClass) {
            j++;
            while (j < srclen && rz_IsIdentPart(src[j]))
                j++;
            *nextp = j;
            return JS_TRUE;
        }
        j++;
    }
    return JS_FALSE;
}

JSBool
js_SkipFunctionBody(const jschar *src, uint32 srclen, uint32 bodyStart,
                    uint32 *endp, uintN *nlinesp, uint32 *flagsp)
{
    uint32 i;
    int depth;
    int operand;
    int lineClean;
    uintN nlines;
    uint32 flags;
    int kind[RZ_LAZY_MAX_NEST];    /* RZ_M_CODE / RZ_M_TEMPLATE */
    int braceBase[RZ_LAZY_MAX_NEST]; /* brace depth at each ${ */
    int sp;

    i = bodyStart;
    depth = 1;              /* the opening '{' was already consumed */
    operand = 1;            /* after '{' a statement (operand) is expected */
    lineClean = 1;          /* only whitespace since the last line start */
    nlines = 0;
    flags = 0;
    sp = 1;
    kind[0] = RZ_M_CODE;

    while (i < srclen) {
        jschar c = src[i];
        jschar c2;

        if (rz_IsLineTerm(c)) {
            if (c == '\r' && i + 1 < srclen && src[i + 1] == '\n')
                i++;
            nlines++;
            lineClean = 1;
            i++;
            continue;
        }
        if (rz_IsSpace(c)) {
            i++;
            continue;
        }

        if (sp > 0 && kind[sp - 1] == RZ_M_TEMPLATE) {
            /* template literal text */
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '`') {
                sp--;
                operand = 0;
                lineClean = 0;
                i++;
                continue;
            }
            if (c == '$' && i + 1 < srclen && src[i + 1] == '{') {
                if (sp >= RZ_LAZY_MAX_NEST)
                    return JS_FALSE;
                braceBase[sp] = depth;
                kind[sp] = RZ_M_CODE;
                sp++;
                operand = 1;
                lineClean = 0;
                i += 2;
                continue;
            }
            i++;
            continue;
        }

        /* code mode */
        if (c == '{') {
            depth++;
            operand = 1;
            lineClean = 0;
            i++;
            continue;
        }
        if (c == '}') {
            if (sp > 1 && kind[sp - 1] == RZ_M_CODE && depth == braceBase[sp - 1]) {
                /* closes a ${ ... } inside a template literal */
                sp--;
                i++;
                continue;
            }
            depth--;
            if (depth == 0) {
                /* peek for an immediate invocation:  } (  */
                uint32 k = i + 1;
                while (k < srclen) {
                    jschar d = src[k];
                    if (rz_IsSpace(d) || rz_IsLineTerm(d)) {
                        k++;
                        continue;
                    }
                    if (d == '/' && k + 1 < srclen && src[k + 1] == '/') {
                        k = rz_SkipLineComment(src, srclen, k);
                        continue;
                    }
                    if (d == '/' && k + 1 < srclen && src[k + 1] == '*') {
                        uint32 dummy;
                        uintN nl = 0;
                        if (!rz_SkipBlockComment(src, srclen, k, &dummy, &nl))
                            break;
                        k = dummy;
                        continue;
                    }
                    break;
                }
                if (k < srclen && src[k] == '(')
                    flags |= RZ_SKIP_IIFE;
                *endp = i + 1;
                *nlinesp = nlines;
                *flagsp = flags;
                return JS_TRUE;
            }
            operand = 0;
            lineClean = 0;
            i++;
            continue;
        }
        if (c == '\'' || c == '"') {
            uint32 next;
            if (!rz_SkipString(src, srclen, i, &next))
                return JS_FALSE;
            i = next;
            operand = 0;
            lineClean = 0;
            continue;
        }
        if (c == '`') {
            if (sp >= RZ_LAZY_MAX_NEST)
                return JS_FALSE;
            kind[sp] = RZ_M_TEMPLATE;
            sp++;
            lineClean = 0;
            i++;
            continue;
        }
        if (c == '/') {
            c2 = (i + 1 < srclen) ? src[i + 1] : 0;
            if (c2 == '/') {
                i = rz_SkipLineComment(src, srclen, i);
                continue;
            }
            if (c2 == '*') {
                uint32 next;
                if (!rz_SkipBlockComment(src, srclen, i, &next, &nlines))
                    return JS_FALSE;
                i = next;
                continue;
            }
            if (operand) {
                uint32 next;
                if (rz_SkipRegex(src, srclen, i, &next)) {
                    i = next;
                    operand = 0;
                    lineClean = 0;
                    continue;
                }
                /* unterminated regex: it was division after all */
            }
            operand = 1;    /* division or divide-assign */
            lineClean = 0;
            i++;
            continue;
        }
        if (c == '<' && i + 3 < srclen && src[i + 1] == '!' &&
            src[i + 2] == '-' && src[i + 3] == '-') {
            i = rz_SkipLineComment(src, srclen, i);
            continue;
        }
        if (c == '-' && lineClean && i + 2 < srclen && src[i + 1] == '-' &&
            src[i + 2] == '>') {
            i = rz_SkipLineComment(src, srclen, i);
            continue;
        }
        if (rz_IsIdentStart(c)) {
            uint32 j = i;
            while (j < srclen && rz_IsIdentPart(src[j]))
                j++;
            if (rz_WordOperand(src, i, j))
                operand = 1;
            else
                operand = 0;
            flags |= rz_WordFlags(src, i, j);
            lineClean = 0;
            i = j;
            continue;
        }
        if ((c >= '0' && c <= '9') ||
            (c == '.' && i + 1 < srclen && src[i + 1] >= '0' && src[i + 1] <= '9')) {
            uint32 j = i;
            while (j < srclen) {
                jschar d = src[j];
                if (rz_IsIdentPart(d) || d == '.') {
                    j++;
                    continue;
                }
                if ((d == '+' || d == '-') && j > i &&
                    (src[j - 1] == 'e' || src[j - 1] == 'E')) {
                    j++;
                    continue;
                }
                break;
            }
            operand = 0;
            lineClean = 0;
            i = j;
            continue;
        }
        /* punctuators */
        if (c == ')' || c == ']') {
            operand = 0;
        } else if ((c == '+' && i + 1 < srclen && src[i + 1] == '+') ||
                   (c == '-' && i + 1 < srclen && src[i + 1] == '-')) {
            operand = 0;    /* postfix ++/-- ends an operand */
            i++;
        } else {
            operand = 1;
        }
        lineClean = 0;
        i++;
    }
    return JS_FALSE;        /* unbalanced: let the real parser report it */
}

/* ------------------------------------------------------------------ */
/* Parse-side driver                                                   */

JSBool
jslazy_CanSkip(JSContext *cx, JSTokenStream *ts, JSBool inFunction,
               JSBool inForLet, uint16 bailFlags)
{
    if (!jslazy_Enabled(cx))
        return JS_FALSE;
    if (bailFlags)
        return JS_FALSE;    /* generators / async: parse eagerly */
    if (inForLet)
        return JS_FALSE;    /* card 197 renames into bodies: parse eagerly */
    if (!inFunction)
        return JS_FALSE;    /* only nested functions (depth >= 1) */
    if (ts->file || !ts->userbuf.base)
        return JS_FALSE;
    if (!jslazy_FindSource(ts))
        return JS_FALSE;
    return JS_TRUE;
}

JSLazyScript *
jslazy_SkipFunctionBody(JSContext *cx, JSTokenStream *ts, uint32 options)
{
    JSToken *tok;
    JSScriptSource *src;
    const jschar *base;
    uint32 srclen, braceOff, bodyStart, end, flags;
    ptrdiff_t seglen;
    uint32 segstart;
    uintN nlines;
    JSLazyScript *lazy;

    if (ts->file || !ts->userbuf.base)
        return NULL;
    tok = &CURRENT_TOKEN(ts);
    if (tok->type != TOK_LC)
        return NULL;
    if (tok->pos.begin.lineno != ts->lineno)
        return NULL;
    src = jslazy_FindSource(ts);
    if (!src)
        return NULL;

    /* Map the '{' token to an absolute offset in ts->userbuf.  The current
       linebuf segment was copied from userbuf and userbuf.ptr sits one past
       it, so segment start = userbuf.ptr - segment length. */
    base = ts->userbuf.base;
    srclen = (uint32) (ts->userbuf.limit - ts->userbuf.base);
    seglen = PTRDIFF(ts->linebuf.limit, ts->linebuf.base, jschar);
    if (tok->pos.begin.index < ts->linepos ||
        tok->pos.begin.index >= ts->linepos + seglen)
        return NULL;
    if (ts->linebuf.base[tok->pos.begin.index - ts->linepos] != (jschar) '{')
        return NULL;
    segstart = (uint32) (PTRDIFF(ts->userbuf.ptr, ts->userbuf.base, jschar) -
                         seglen);
    braceOff = segstart + (uint32) (tok->pos.begin.index - ts->linepos);
    if (braceOff + 1 >= srclen)
        return NULL;
    bodyStart = braceOff + 1;

    if (!js_SkipFunctionBody(base, srclen, bodyStart, &end, &nlines, &flags))
        return NULL;        /* unbalanced: parse eagerly, report errors */
    if (flags & (RZ_SKIP_WORD_EVAL | RZ_SKIP_WORD_WITH |
                 RZ_SKIP_WORD_YIELD | RZ_SKIP_WORD_AWAIT))
        return NULL;        /* semantics need the eager parse */
    if (flags & RZ_SKIP_IIFE)
        return NULL;        /* immediately invoked: parse eagerly */
    if (end - 1 - bodyStart < RZ_LAZY_MIN_BODY)
        return NULL;        /* too small to be worth it */

    lazy = (JSLazyScript *) JS_malloc(cx, sizeof(JSLazyScript));
    if (!lazy) {
        JS_ReportOutOfMemory(cx);
        return NULL;
    }
    lazy->source = src;
    src->refcount++;
    lazy->start = bodyStart;
    lazy->end = end - 1;    /* offset of the closing '}' */
    lazy->lineno = tok->pos.begin.lineno;
    lazy->options = options & RZ_LAZY_OPT_MASK;

    /* Reposition the token stream so the next scanned token is the body's
       closing '}'.  Force a linebuf refill from the new userbuf offset. */
    ts->lookahead = 0;
    ts->ungetpos = 0;
    ts->saveEOL = NULL;
    ts->linebuf.ptr = ts->linebuf.limit;
    ts->userbuf.ptr = ts->userbuf.base + (end - 1);
    ts->flags &= ~(TSF_EOF | TSF_UNEXPECTED_EOF);
    ts->flags |= TSF_NLFLAG;
    ts->linelen = 0;
    ts->lineno = tok->pos.begin.lineno + nlines;
    return lazy;
}

/* ------------------------------------------------------------------ */
/* Delazification                                                     */

JSBool
js_DelazifyFunction(JSContext *cx, JSFunction *fun)
{
    JSLazyScript *lazy;
    JSScriptSource *src;
    jschar *chars;
    uint32 len, i;
    JSTokenStream *ts;
    JSBool ok;
    uint32 saveOptions;
    JSPrincipals *principals;
    JSTempValueRooter tvr;

    if (!FUN_INTERPRETED(fun) || !(fun->flags & JSFUN_LAZY))
        return JS_TRUE;
    lazy = jslazy_Lookup(fun);
    if (!lazy) {
        fun->flags &= ~JSFUN_LAZY;
        return JS_TRUE;
    }
    src = lazy->source;

    /* Root the function object across the compiling GC. */
    JS_PUSH_SINGLE_TEMP_ROOT(cx, OBJECT_TO_JSVAL(fun->object), &tvr);

    len = lazy->end - lazy->start;
    chars = (jschar *) JS_malloc(cx, (len + 1) * sizeof(jschar));
    if (!chars) {
        JS_POP_TEMP_ROOT(cx, &tvr);
        return JS_FALSE;
    }
    if (src->latin1) {
        for (i = 0; i < len; i++)
            chars[i] = (jschar) src->text.u8[lazy->start + i];
    } else {
        memcpy(chars, src->text.u16 + lazy->start, len * sizeof(jschar));
    }
    chars[len] = 0;

    /* Preserve the placeholder script's principals so the recompiled script
       matches (XUL prototype cache XDR transcodes them). */
    principals = (fun->u.i.script) ? fun->u.i.script->principals : NULL;
    if (principals)
        JSPRINCIPALS_HOLD(cx, principals);

    ts = js_NewTokenStream(cx, chars, len, src->filename, lazy->lineno,
                           principals);
    if (!ts) {
        if (principals)
            JSPRINCIPALS_DROP(cx, principals);
        JS_free(cx, chars);
        JS_POP_TEMP_ROOT(cx, &tvr);
        return JS_FALSE;
    }

    /* Replay the parse-time strict/werror options for identical behavior. */
    saveOptions = cx->options;
    cx->options = (saveOptions & ~RZ_LAZY_OPT_MASK) |
                  (lazy->options & RZ_LAZY_OPT_MASK);

    /* Drop the placeholder script so js_NewScriptFromCG can install the
       real one. */
    if (fun->u.i.script) {
        js_DestroyScript(cx, fun->u.i.script);
        fun->u.i.script = NULL;
    }

    ok = js_CompileFunctionBody(cx, ts, fun);

    cx->options = saveOptions;
    js_CloseTokenStream(cx, ts);
    if (principals)
        JSPRINCIPALS_DROP(cx, principals);
    JS_free(cx, chars);
    if (ok) {
        fun->flags &= ~JSFUN_LAZY;
        jslazy_FreeLazy(cx, jslazy_Unregister(cx, fun));
    }
    JS_POP_TEMP_ROOT(cx, &tvr);
    return ok;
}
