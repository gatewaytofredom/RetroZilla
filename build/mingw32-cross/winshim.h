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
