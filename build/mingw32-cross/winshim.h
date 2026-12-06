/* RetroZilla mingw cross: force-included first in every TU.
   mingw-w64 winbase.h defines GetCurrentTime() as a macro, which collides
   with nsIDOMSVGSVGElement::GetCurrentTime.  Include windows.h here (its
   include guards make later includes no-ops) and drop the macro. */
#include <windows.h>
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif
/* wingdi.h defines ERROR 0, colliding with nsIDOMNSEvent's ERROR enum. */
#ifdef ERROR
#undef ERROR
#endif
/* winuser.h maps these to A/W variants, colliding with mozilla methods. */
#ifdef GetClassName
#undef GetClassName
#endif
/* wingdi.h maps GetObject to GetObjectA/W, colliding with DOM GetObject. */
#ifdef GetObject
#undef GetObject
#endif
/* winuser.h maps CreateEvent to CreateEventA/W, colliding with DOM CreateEvent. */
#ifdef CreateEvent
#undef CreateEvent
#endif
/* winnls.h maps CompareString to A/W, colliding with nsICollation::CompareString. */
#ifdef CompareString
#undef CompareString
#endif
/* fileapi.h maps CreateDirectory to A/W, colliding with nsAbMDBDirFactory. */
#ifdef CreateDirectory
#undef CreateDirectory
#endif
