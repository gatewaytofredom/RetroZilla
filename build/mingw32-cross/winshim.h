/* RetroZilla mingw cross: force-included first in every TU.
   mingw-w64 winbase.h defines GetCurrentTime() as a macro, which collides
   with nsIDOMSVGSVGElement::GetCurrentTime.  Include windows.h here (its
   include guards make later includes no-ops) and drop the macro. */
#include <windows.h>
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif
/* wingdi.h defines ERROR 0 as a macro, which rewrites nsIDOMNSEvent's
   ERROR enum and breaks it.  Drop the macro but keep the identifier as a
   plain enum constant, so C callers (e.g. cairo-win32-surface.c) still see
   it while class-scope enums such as nsIDOMNSEvent::ERROR are unaffected. */
#ifdef ERROR
#undef ERROR
#endif
enum { ERROR = 0 };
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
/* The #undefs above keep the A/W macros from rewriting mozilla method
   declarations (e.g. nsIDOMDocumentEvent::CreateEvent), but they also hide
   the generic Win32 entry-point names from plain callers of those APIs.
   Redeclare the generic names here as forwarders to the A variants; the
   definitions live in mingw_crt_compat.c, which the compiler wrapper links
   into every binary.  Declaring a global function does not affect class
   member declarations, so both mozilla methods and Win32 callers work. */
#ifdef __cplusplus
extern "C" {
#endif
int WINAPI GetClassName(HWND hWnd, LPSTR lpClassName, int nMaxCount);
int WINAPI GetObject(HGDIOBJ h, int cbBuffer, LPVOID pv);
HANDLE WINAPI CreateEvent(LPSECURITY_ATTRIBUTES lpEventAttributes,
                          BOOL bManualReset, BOOL bInitialState, LPCSTR lpName);
int WINAPI CompareString(LCID Locale, DWORD dwCmpFlags, LPCSTR lpString1,
                         int cchCount1, LPCSTR lpString2, int cchCount2);
BOOL WINAPI CreateDirectory(LPCSTR lpPathName,
                            LPSECURITY_ATTRIBUTES lpSecurityAttributes);
#ifdef __cplusplus
}
#endif
