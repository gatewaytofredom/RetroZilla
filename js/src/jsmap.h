/* RetroZilla (card 043): ES6-style Map and Set collections.
 *
 * Backed by a plain JS Array stored in reserved slot 0 of the collection
 * object (Map stores [k0,v0,k1,v1,...], Set stores [e0,e1,...]), so all
 * jsval keys/values are GC-traced through the array.  Key equality is
 * SameValueZero (NaN equals NaN, +0 equals -0, strings by content,
 * objects by identity).  Iteration is insertion-ordered via iterator
 * objects exposing the "@@iterator" protocol (see card 042).
 */
#ifndef jsmap_h___
#define jsmap_h___

#include "jstypes.h"
#include "jsapi.h"

JS_BEGIN_EXTERN_C

extern JSBool
js_InitMapSetClass(JSContext *cx, JSObject *obj);

JS_END_EXTERN_C

#endif /* jsmap_h___ */
