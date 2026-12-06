/* RetroZilla (card 055): lightweight IntersectionObserver/ResizeObserver.
 * Implemented as a JS shim installed lazily on the window global (same
 * pattern as card 054 MutationObserver), so no presShell changes are needed:
 * a single throttled timer evaluates all registered observers.
 */
#ifndef nsDOMObservers_h___
#define nsDOMObservers_h___

class nsGlobalWindow;

#include "prtypes.h"
#include "jstypes.h"
#include "jsapi.h"

PRBool RZInstallObserversShim(nsGlobalWindow* aWin, JSObject* aGlobal);

#endif /* nsDOMObservers_h___ */
