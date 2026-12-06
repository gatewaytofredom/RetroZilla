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
