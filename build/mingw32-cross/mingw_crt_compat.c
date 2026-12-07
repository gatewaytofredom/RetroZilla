/* RetroZilla MinGW cross: Windows 95 CRT compatibility shims.
 *
 * mingw-w64's libmingwex scanf implementation (mingw_vfscanf.o) calls
 * strtoll/strtoull (and the wide variants).  The msvcrt import library
 * resolves those to the _strtoi64/_strtoui64/_wcstoi64/_wcstoui64
 * exports, which do not exist in the Windows 95 msvcrt.dll.  Provide
 * our own pure-parsing implementations so the import stubs are never
 * pulled in.  This file is compiled only by the MinGW cross shims in
 * this directory, never by VC6, and uses no CRT calls beyond errno.
 *
 * Do not include <stdlib.h> or <wchar.h> here: mingw-w64 declares
 * these functions as inline overrides in those headers, which would
 * conflict with the definitions below.
 *
 * The second half of this file provides Windows 95 floor shims for the
 * Vista+ kernel32 entry points that Ubuntu gcc-13's monolithic libgcc
 * gthr-win32.o / gthr-win32-cond.o reference through dllimport pointers
 * (kanban card 205).  Defining those symbols here makes the linker resolve
 * them locally, so no kernel32 import for them is ever emitted.
 */
#include <stddef.h>
#include <errno.h>

typedef long long rz_ll;
typedef unsigned long long rz_ull;

#define RZ_LLONG_MAX  ((rz_ll) 0x7fffffffffffffffLL)
#define RZ_LLONG_MIN  ((rz_ll) -0x7fffffffffffffffLL - 1)
#define RZ_ULLONG_MAX ((rz_ull) 0xffffffffffffffffULL)

static int
rz_is_space_c(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

static int
rz_is_space_w(wchar_t c)
{
    return c == L' ' || c == L'\t' || c == L'\n' || c == L'\v' || c == L'\f' || c == L'\r';
}

static int
rz_digit_c(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

static int
rz_digit_w(wchar_t c)
{
    if (c >= L'0' && c <= L'9') return (int) (c - L'0');
    if (c >= L'a' && c <= L'z') return (int) (c - L'a') + 10;
    if (c >= L'A' && c <= L'Z') return (int) (c - L'A') + 10;
    return -1;
}

long long
strtoll(const char *nptr, char **endptr, int base)
{
    const char *s = nptr;
    rz_ull acc = 0;
    int neg = 0;
    int d;
    int any = 0;
    rz_ull cutoff;
    int cutlim;

    if (base < 0 || base == 1 || base > 36) {
        if (endptr) *endptr = (char *) nptr;
        errno = EINVAL;
        return 0;
    }
    while (rz_is_space_c(*s)) s++;
    if (*s == '+') s++;
    else if (*s == '-') { neg = 1; s++; }
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (*s == '0') ? 8 : 10;
    }
    cutoff = neg ? (rz_ull) RZ_LLONG_MAX + 1 : (rz_ull) RZ_LLONG_MAX;
    cutlim = (int) (cutoff % (rz_ull) base);
    cutoff /= (rz_ull) base;
    for (;;) {
        d = rz_digit_c(*s);
        if (d < 0 || d >= base) break;
        s++;
        any = 1;
        if (acc > cutoff || (acc == cutoff && (rz_ull) d > (rz_ull) cutlim)) {
            errno = ERANGE;
            return neg ? (long long) RZ_LLONG_MIN : (long long) RZ_LLONG_MAX;
        }
        acc = acc * (rz_ull) base + (rz_ull) d;
    }
    if (endptr) *endptr = (char *) (any ? s : nptr);
    if (!any) return 0;
    if (neg) return (long long) (-(rz_ll) acc);
    return (long long) acc;
}

unsigned long long
strtoull(const char *nptr, char **endptr, int base)
{
    const char *s = nptr;
    rz_ull acc = 0;
    int neg = 0;
    int d;
    int any = 0;
    rz_ull cutoff = RZ_ULLONG_MAX / (rz_ull) base;
    int cutlim;

    if (base < 0 || base == 1 || base > 36) {
        if (endptr) *endptr = (char *) nptr;
        errno = EINVAL;
        return 0;
    }
    while (rz_is_space_c(*s)) s++;
    if (*s == '+') s++;
    else if (*s == '-') { neg = 1; s++; }
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (*s == '0') ? 8 : 10;
    }
    cutlim = (int) (RZ_ULLONG_MAX % (rz_ull) base);
    for (;;) {
        d = rz_digit_c(*s);
        if (d < 0 || d >= base) break;
        s++;
        any = 1;
        if (acc > cutoff || (acc == cutoff && (rz_ull) d > (rz_ull) cutlim)) {
            errno = ERANGE;
            return RZ_ULLONG_MAX;
        }
        acc = acc * (rz_ull) base + (rz_ull) d;
    }
    if (endptr) *endptr = (char *) (any ? s : nptr);
    if (!any) return 0;
    if (neg) return (unsigned long long) (-(rz_ll) acc);
    return acc;
}

long long
wcstoll(const wchar_t *nptr, wchar_t **endptr, int base)
{
    const wchar_t *s = nptr;
    rz_ull acc = 0;
    int neg = 0;
    int d;
    int any = 0;
    rz_ull cutoff;
    int cutlim;

    if (base < 0 || base == 1 || base > 36) {
        if (endptr) *endptr = (wchar_t *) nptr;
        errno = EINVAL;
        return 0;
    }
    while (rz_is_space_w(*s)) s++;
    if (*s == L'+') s++;
    else if (*s == L'-') { neg = 1; s++; }
    if ((base == 0 || base == 16) && s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (*s == L'0') ? 8 : 10;
    }
    cutoff = neg ? (rz_ull) RZ_LLONG_MAX + 1 : (rz_ull) RZ_LLONG_MAX;
    cutlim = (int) (cutoff % (rz_ull) base);
    cutoff /= (rz_ull) base;
    for (;;) {
        d = rz_digit_w(*s);
        if (d < 0 || d >= base) break;
        s++;
        any = 1;
        if (acc > cutoff || (acc == cutoff && (rz_ull) d > (rz_ull) cutlim)) {
            errno = ERANGE;
            return neg ? (long long) RZ_LLONG_MIN : (long long) RZ_LLONG_MAX;
        }
        acc = acc * (rz_ull) base + (rz_ull) d;
    }
    if (endptr) *endptr = (wchar_t *) (any ? s : nptr);
    if (!any) return 0;
    if (neg) return (long long) (-(rz_ll) acc);
    return (long long) acc;
}

unsigned long long
wcstoull(const wchar_t *nptr, wchar_t **endptr, int base)
{
    const wchar_t *s = nptr;
    rz_ull acc = 0;
    int neg = 0;
    int d;
    int any = 0;
    rz_ull cutoff = RZ_ULLONG_MAX / (rz_ull) base;
    int cutlim;

    if (base < 0 || base == 1 || base > 36) {
        if (endptr) *endptr = (wchar_t *) nptr;
        errno = EINVAL;
        return 0;
    }
    while (rz_is_space_w(*s)) s++;
    if (*s == L'+') s++;
    else if (*s == L'-') { neg = 1; s++; }
    if ((base == 0 || base == 16) && s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) {
        s += 2;
        base = 16;
    } else if (base == 0) {
        base = (*s == L'0') ? 8 : 10;
    }
    cutlim = (int) (RZ_ULLONG_MAX % (rz_ull) base);
    for (;;) {
        d = rz_digit_w(*s);
        if (d < 0 || d >= base) break;
        s++;
        any = 1;
        if (acc > cutoff || (acc == cutoff && (rz_ull) d > (rz_ull) cutlim)) {
            errno = ERANGE;
            return RZ_ULLONG_MAX;
        }
        acc = acc * (rz_ull) base + (rz_ull) d;
    }
    if (endptr) *endptr = (wchar_t *) (any ? s : nptr);
    if (!any) return 0;
    if (neg) return (unsigned long long) (-(rz_ll) acc);
    return acc;
}

/* ------------------------------------------------------------------ */
/* Windows 95 floor shims for the gcc-13 libgcc gthr-win32 imports.    */
/*                                                                     */
/* Ubuntu gcc-13 (13-win32 thread model) ships a monolithic            */
/* gthr-win32.o (plus gthr-win32-cond.o) that is pulled into any binary */
/* whose objects use __cxa_guard / __cxa_allocate_exception refs.  Those */
/* objects reference the following Vista+ kernel32 entry points through */
/* dllimport pointers:                                                  */
/*   __imp__GetThreadId@4, __imp__TryEnterCriticalSection@4,           */
/*   __imp__InitializeConditionVariable@4,                              */
/*   __imp__SleepConditionVariableCS@12,                                */
/*   __imp__WakeConditionVariable@4, __imp__WakeAllConditionVariable@4  */
/* With no local definition the linker turns each into a kernel32       */
/* import, which does not exist on Windows 95 OSR2.  The definitions    */
/* below export the shims under exactly those COFF symbol names (plus   */
/* the plain stdcall thunks _Name@n), so the linker resolves them       */
/* locally and never emits the import.  Only Win95-available kernel32   */
/* primitives are used.  This TU deliberately does not include          */
/* <windows.h> (its dllimport declarations would clash with the         */
/* definitions), so the needed types and externs are declared here.     */
/* ------------------------------------------------------------------ */

typedef unsigned long rz_dword;
typedef int rz_bool;
typedef void *rz_handle;
typedef void *rz_lpvoid;

/* Opaque stand-ins for the Win32 struct types; they are only ever passed
   by pointer, so pointer compatibility with the real types is enough. */
typedef struct rz_cs_opaque { char rz_bytes[24]; } rz_critical_section;
typedef rz_critical_section *rz_lpcritical_section;
/* The real i386 CONDITION_VARIABLE is a single PVOID. */
typedef struct rz_condvar { void *Ptr; } rz_condition_variable;

#define RZ_API __attribute__((stdcall))

/* Win95-available kernel32 entry points used by the shims.  Declared as
   plain stdcall externs so their references resolve through the ordinary
   import-library thunks. */
extern void RZ_API EnterCriticalSection(rz_lpcritical_section lpcs);
extern void RZ_API LeaveCriticalSection(rz_lpcritical_section lpcs);
extern rz_handle RZ_API CreateEventA(rz_lpvoid sa, rz_bool bManualReset,
                                     rz_bool bInitialState, const char *name);
extern rz_dword RZ_API WaitForSingleObject(rz_handle h, rz_dword ms);
extern rz_bool RZ_API SetEvent(rz_handle h);
extern rz_dword RZ_API TlsAlloc(void);
extern rz_lpvoid RZ_API TlsGetValue(rz_dword slot);
extern rz_bool RZ_API TlsSetValue(rz_dword slot, rz_lpvoid val);
extern void RZ_API Sleep(rz_dword ms);

#define RZ_TLS_OUT_OF_INDEXES ((rz_dword) 0xFFFFFFFFUL)

static rz_dword rz_tls_thread_id_slot = RZ_TLS_OUT_OF_INDEXES;
static rz_dword rz_next_thread_id = 1;

/* kernel32!GetThreadId is Vista+.  gthr-win32 only needs an opaque
   per-thread value (the tree's real thread ids come from NSPR), so hand
   out ids from a TLS slot. */
static rz_dword RZ_API
rz_shim_GetThreadId(rz_handle hThread)
{
    rz_dword slot = rz_tls_thread_id_slot;
    rz_dword id;
    (void) hThread;
    if (slot == RZ_TLS_OUT_OF_INDEXES) {
        slot = TlsAlloc();
        rz_tls_thread_id_slot = slot;
    }
    if (slot == RZ_TLS_OUT_OF_INDEXES)
        return 0;
    id = (rz_dword) (unsigned long) TlsGetValue(slot);
    if (id == 0) {
        id = rz_next_thread_id;
        rz_next_thread_id = id + 1;
        TlsSetValue(slot, (rz_lpvoid) (unsigned long) id);
    }
    return id;
}

/* kernel32!TryEnterCriticalSection is absent on Win95.  The gthr trylock
   path is never taken in this tree, so blocking on EnterCriticalSection
   and reporting success is safe. */
static rz_bool RZ_API
rz_shim_TryEnterCriticalSection(rz_lpcritical_section lpcs)
{
    EnterCriticalSection(lpcs);
    return 1;
}

/* The four kernel32 condition-variable APIs are Vista+.  Emulate them on
   top of a Win95 auto-reset event.  The gthr condvar path is never used in
   this tree (NSPR provides all real synchronization), so the sleep path
   only needs to be safe, not perfectly race-free. */
static void RZ_API
rz_shim_InitializeConditionVariable(rz_condition_variable *cv)
{
    cv->Ptr = (void *) CreateEventA((rz_lpvoid) 0, 0, 0, (const char *) 0);
}

static rz_bool RZ_API
rz_shim_SleepConditionVariableCS(rz_condition_variable *cv,
                                 rz_lpcritical_section lpcs, rz_dword ms)
{
    rz_handle ev = (rz_handle) cv->Ptr;
    LeaveCriticalSection(lpcs);
    if (ev != (rz_handle) 0)
        WaitForSingleObject(ev, ms);
    else
        Sleep(ms);
    EnterCriticalSection(lpcs);
    return 1;
}

static void RZ_API
rz_shim_WakeConditionVariable(rz_condition_variable *cv)
{
    if (cv->Ptr != (void *) 0)
        SetEvent((rz_handle) cv->Ptr);
}

static void RZ_API
rz_shim_WakeAllConditionVariable(rz_condition_variable *cv)
{
    /* An auto-reset event wakes a single waiter; acceptable here because
       the gthr condvar path is unused in this tree. */
    if (cv->Ptr != (void *) 0)
        SetEvent((rz_handle) cv->Ptr);
}

/* Plain stdcall thunks under the real entry-point symbol names, and the
   dllimport pointer variables the gcc-13 gthr objects reference.  Because
   this object is linked into every binary, all of these resolve locally. */
rz_dword RZ_API rz_thunk_GetThreadId(rz_handle hThread) __asm__("_GetThreadId@4");
rz_dword RZ_API rz_thunk_GetThreadId(rz_handle hThread)
{
    return rz_shim_GetThreadId(hThread);
}
void *rz_imp_GetThreadId __asm__("__imp__GetThreadId@4") = (void *) &rz_shim_GetThreadId;

rz_bool RZ_API rz_thunk_TryEnterCriticalSection(rz_lpcritical_section lpcs) __asm__("_TryEnterCriticalSection@4");
rz_bool RZ_API rz_thunk_TryEnterCriticalSection(rz_lpcritical_section lpcs)
{
    return rz_shim_TryEnterCriticalSection(lpcs);
}
void *rz_imp_TryEnterCriticalSection __asm__("__imp__TryEnterCriticalSection@4") = (void *) &rz_shim_TryEnterCriticalSection;

void RZ_API rz_thunk_InitializeConditionVariable(rz_condition_variable *cv) __asm__("_InitializeConditionVariable@4");
void RZ_API rz_thunk_InitializeConditionVariable(rz_condition_variable *cv)
{
    rz_shim_InitializeConditionVariable(cv);
}
void *rz_imp_InitializeConditionVariable __asm__("__imp__InitializeConditionVariable@4") = (void *) &rz_shim_InitializeConditionVariable;

rz_bool RZ_API rz_thunk_SleepConditionVariableCS(rz_condition_variable *cv, rz_lpcritical_section lpcs, rz_dword ms) __asm__("_SleepConditionVariableCS@12");
rz_bool RZ_API rz_thunk_SleepConditionVariableCS(rz_condition_variable *cv, rz_lpcritical_section lpcs, rz_dword ms)
{
    return rz_shim_SleepConditionVariableCS(cv, lpcs, ms);
}
void *rz_imp_SleepConditionVariableCS __asm__("__imp__SleepConditionVariableCS@12") = (void *) &rz_shim_SleepConditionVariableCS;

void RZ_API rz_thunk_WakeConditionVariable(rz_condition_variable *cv) __asm__("_WakeConditionVariable@4");
void RZ_API rz_thunk_WakeConditionVariable(rz_condition_variable *cv)
{
    rz_shim_WakeConditionVariable(cv);
}
void *rz_imp_WakeConditionVariable __asm__("__imp__WakeConditionVariable@4") = (void *) &rz_shim_WakeConditionVariable;

void RZ_API rz_thunk_WakeAllConditionVariable(rz_condition_variable *cv) __asm__("_WakeAllConditionVariable@4");
void RZ_API rz_thunk_WakeAllConditionVariable(rz_condition_variable *cv)
{
    rz_shim_WakeAllConditionVariable(cv);
}
void *rz_imp_WakeAllConditionVariable __asm__("__imp__WakeAllConditionVariable@4") = (void *) &rz_shim_WakeAllConditionVariable;

/* winshim.h #undefs the A/W macros for GetClassName/GetObject/CreateEvent/
   CompareString/CreateDirectory (they collide with mozilla method names) and
   redeclares the generic names as stdcall forwarders to the A variants.
   Define those forwarders here; the Win95-available A variants do the real
   work.  A plain cdecl CreateDirectory is kept as well: C objects compiled
   before the winshim.h redeclaration (e.g. NSPR w95io.o) reference the
   implicit-declaration cdecl symbol _CreateDirectory. */
extern int RZ_API GetClassNameA(rz_handle hWnd, char *lpClassName, int nMaxCount);
extern rz_handle RZ_API GetModuleHandleA(const char *lpModuleName);
extern rz_lpvoid RZ_API GetProcAddress(rz_handle hModule, const char *lpProcName);
extern int RZ_API CompareStringA(rz_dword Locale, rz_dword dwCmpFlags,
                                 const char *lpString1, int cchCount1,
                                 const char *lpString2, int cchCount2);
extern rz_bool RZ_API CreateDirectoryA(const char *lpPathName,
                                       rz_lpvoid lpSecurityAttributes);

int RZ_API
GetClassName(rz_handle hWnd, char *lpClassName, int nMaxCount)
{
    return GetClassNameA(hWnd, lpClassName, nMaxCount);
}

/* GetObjectA lives in gdi32.dll, which is not linked into every binary, so
   resolve it dynamically through kernel32 (always linked) instead of
   creating a direct import. */
typedef int (RZ_API *rz_GetObjectA_fn)(rz_handle h, int cbBuffer, rz_lpvoid pv);
static rz_GetObjectA_fn rz_GetObjectA_ptr;

int RZ_API
GetObject(rz_handle h, int cbBuffer, rz_lpvoid pv)
{
    if (rz_GetObjectA_ptr == (rz_GetObjectA_fn) 0) {
        rz_handle gdi = GetModuleHandleA("gdi32.dll");
        if (gdi != (rz_handle) 0)
            rz_GetObjectA_ptr = (rz_GetObjectA_fn) GetProcAddress(gdi, "GetObjectA");
    }
    if (rz_GetObjectA_ptr == (rz_GetObjectA_fn) 0)
        return 0;
    return rz_GetObjectA_ptr(h, cbBuffer, pv);
}

rz_handle RZ_API
CreateEvent(rz_lpvoid lpEventAttributes, rz_bool bManualReset,
            rz_bool bInitialState, const char *lpName)
{
    return CreateEventA(lpEventAttributes, bManualReset, bInitialState, lpName);
}

int RZ_API
CompareString(rz_dword Locale, rz_dword dwCmpFlags, const char *lpString1,
              int cchCount1, const char *lpString2, int cchCount2)
{
    return CompareStringA(Locale, dwCmpFlags, lpString1, cchCount1,
                          lpString2, cchCount2);
}

rz_bool RZ_API
CreateDirectory(rz_handle lpPathName, rz_lpvoid lpSecurityAttributes)
{
    return CreateDirectoryA((const char *) lpPathName, lpSecurityAttributes);
}

rz_bool
rz_cdecl_CreateDirectory(const char *lpPathName, rz_lpvoid lpSecurityAttributes)
    __asm__("_CreateDirectory");

rz_bool
rz_cdecl_CreateDirectory(const char *lpPathName, rz_lpvoid lpSecurityAttributes)
{
    return CreateDirectoryA(lpPathName, lpSecurityAttributes);
}
