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
 * The Original Code is RetroZilla.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef jspromise_h___
#define jspromise_h___

#include "jsapi.h"
#include "jspubtd.h"

JS_BEGIN_EXTERN_C

typedef struct JSMicrotask {
    jsval callback;
    jsval arg0;
    jsval arg1;
    struct JSMicrotask *next;
} JSMicrotask;

extern JSClass js_PromiseClass;

extern JSObject *
js_InitPromiseClass(JSContext *cx, JSObject *obj);

extern void
js_MarkMicrotaskQueue(JSContext *cx);

extern JS_PUBLIC_API(JSBool)
JS_EnqueueMicrotask(JSContext *cx, jsval callback, jsval arg0, jsval arg1);

extern JS_PUBLIC_API(void)
JS_DrainMicrotasks(JSContext *cx);

JS_END_EXTERN_C

#endif /* jspromise_h___ */
