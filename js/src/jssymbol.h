/* RetroZilla (card 042): Symbol shim and @@iterator protocol.
 *
 * NOTE: Gecko 1.8 uses all four even jsval tag values (object/double/
 * string/boolean), so a true primitive Symbol tag is not available without
 * re-tagging the whole engine.  Symbol() therefore returns a unique object
 * of class "Symbol"; Symbol.iterator is the well-known string "@@iterator"
 * so that obj[Symbol.iterator] works with ordinary string property keys.
 */
#ifndef jssymbol_h___
#define jssymbol_h___

#include "jstypes.h"
#include "jsapi.h"

JS_BEGIN_EXTERN_C

extern JSBool
js_InitSymbolClass(JSContext *cx, JSObject *obj);

JS_END_EXTERN_C

#endif /* jssymbol_h___ */
