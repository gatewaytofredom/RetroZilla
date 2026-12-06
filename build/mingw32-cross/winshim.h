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
#ifdef GetClassInfo
#undef GetClassInfo
#endif
#ifdef RegisterClass
#undef RegisterClass
#endif
#ifdef GetWindowLong
#undef GetWindowLong
#endif
#ifdef SetWindowLong
#undef SetWindowLong
#endif
