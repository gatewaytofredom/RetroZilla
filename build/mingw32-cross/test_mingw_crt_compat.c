/* Host-side C89 test harness for build/mingw32-cross/mingw_crt_compat.c.
 *
 * Compile and run on the host (e.g. Linux):
 *   gcc -Wall -Wextra -Werror -O2 -o /tmp/test_mingw_crt_compat \
 *       build/mingw32-cross/test_mingw_crt_compat.c && /tmp/test_mingw_crt_compat
 *
 * Renames strtoll/strtoull/wcstoll/wcstoull while including mingw_crt_compat.c
 * so there is no symbol clash with the host C library.
 */

#define RZ_MINGW_CRT_COMPAT_STRTOULL_ONLY 1
#define strtoll  rz_test_strtoll
#define strtoull rz_test_strtoull
#define wcstoll  rz_test_wcstoll
#define wcstoull rz_test_wcstoull
#include "mingw_crt_compat.c"
#undef strtoll
#undef strtoull
#undef wcstoll
#undef wcstoull

#include <stdio.h>
#include <string.h>
#include <limits.h>

static int g_pass = 0;
static int g_fail = 0;

static void
check_ull(const char *id,
          const char *input,
          int base,
          rz_ull expected_val,
          int expected_errno,
          ptrdiff_t expected_end_offset)
{
    char *endptr;
    rz_ull got;
    int got_errno;
    ptrdiff_t got_offset;

    endptr = (char *) 0;
    errno = 0;
    got = rz_test_strtoull(input, &endptr, base);
    got_errno = errno;
    got_offset = endptr - input;

    if (got == expected_val && got_errno == expected_errno
        && got_offset == expected_end_offset) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: input=\"%s\" base=%d got=%llu (exp=%llu) "
               "errno=%d (exp=%d) offset=%ld (exp=%ld)\n",
               id, input, base, got, expected_val,
               got_errno, expected_errno,
               (long) got_offset, (long) expected_end_offset);
        g_fail++;
    }
}

static void
check_ull_overflow(const char *id,
                   const char *input,
                   int base)
{
    char *endptr;
    rz_ull got;
    int got_errno;

    endptr = (char *) 0;
    errno = 0;
    got = rz_test_strtoull(input, &endptr, base);
    got_errno = errno;

    if (got == RZ_ULLONG_MAX && got_errno == ERANGE) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: input=\"%s\" base=%d got=%llu (exp=%llu) "
               "errno=%d (exp=%d)\n",
               id, input, base, got, RZ_ULLONG_MAX,
               got_errno, ERANGE);
        g_fail++;
    }
}

static void
check_wull(const char *id,
           const wchar_t *input,
           int base,
           rz_ull expected_val,
           int expected_errno,
           ptrdiff_t expected_end_offset)
{
    wchar_t *endptr;
    rz_ull got;
    int got_errno;
    ptrdiff_t got_offset;

    endptr = (wchar_t *) 0;
    errno = 0;
    got = rz_test_wcstoull(input, &endptr, base);
    got_errno = errno;
    got_offset = endptr - input;

    if (got == expected_val && got_errno == expected_errno
        && got_offset == expected_end_offset) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: base=%d got=%llu (exp=%llu) "
               "errno=%d (exp=%d) offset=%ld (exp=%ld)\n",
               id, base, got, expected_val,
               got_errno, expected_errno,
               (long) got_offset, (long) expected_end_offset);
        g_fail++;
    }
}

static void
check_wull_overflow(const char *id,
                    const wchar_t *input,
                    int base)
{
    wchar_t *endptr;
    rz_ull got;
    int got_errno;

    endptr = (wchar_t *) 0;
    errno = 0;
    got = rz_test_wcstoull(input, &endptr, base);
    got_errno = errno;

    if (got == RZ_ULLONG_MAX && got_errno == ERANGE) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: base=%d got=%llu (exp=%llu) "
               "errno=%d (exp=%d)\n",
               id, base, got, RZ_ULLONG_MAX,
               got_errno, ERANGE);
        g_fail++;
    }
}

static void
check_ll(const char *id,
         const char *input,
         int base,
         rz_ll expected_val,
         int expected_errno,
         ptrdiff_t expected_end_offset)
{
    char *endptr;
    rz_ll got;
    int got_errno;
    ptrdiff_t got_offset;

    endptr = (char *) 0;
    errno = 0;
    got = rz_test_strtoll(input, &endptr, base);
    got_errno = errno;
    got_offset = endptr - input;

    if (got == expected_val && got_errno == expected_errno
        && got_offset == expected_end_offset) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: input=\"%s\" base=%d got=%lld (exp=%lld) "
               "errno=%d (exp=%d) offset=%ld (exp=%ld)\n",
               id, input, base, got, expected_val,
               got_errno, expected_errno,
               (long) got_offset, (long) expected_end_offset);
        g_fail++;
    }
}

static void
check_wll(const char *id,
          const wchar_t *input,
          int base,
          rz_ll expected_val,
          int expected_errno,
          ptrdiff_t expected_end_offset)
{
    wchar_t *endptr;
    rz_ll got;
    int got_errno;
    ptrdiff_t got_offset;

    endptr = (wchar_t *) 0;
    errno = 0;
    got = rz_test_wcstoll(input, &endptr, base);
    got_errno = errno;
    got_offset = endptr - input;

    if (got == expected_val && got_errno == expected_errno
        && got_offset == expected_end_offset) {
        printf("PASS %s\n", id);
        g_pass++;
    } else {
        printf("FAIL %s: base=%d got=%lld (exp=%lld) "
               "errno=%d (exp=%d) offset=%ld (exp=%ld)\n",
               id, base, got, expected_val,
               got_errno, expected_errno,
               (long) got_offset, (long) expected_end_offset);
        g_fail++;
    }
}

int
main(void)
{
    rz_ull null_end_u;
    rz_ull null_end_wu;

    /* --- strtoull: base 0 auto-detection --- */
    check_ull("strtoull_base0_hex", "0x1F", 0, 31ULL, 0, 4);
    check_ull("strtoull_base0_hex_upper", "0X2a", 0, 42ULL, 0, 4);
    check_ull("strtoull_base0_octal", "017", 0, 15ULL, 0, 3);
    check_ull("strtoull_base0_dec", "42", 0, 42ULL, 0, 2);
    check_ull("strtoull_base0_zero", "0", 0, 0ULL, 0, 1);
    check_ull("strtoull_base0_trailing", "0x1Fxyz", 0, 31ULL, 0, 4);

    /* --- strtoull: explicit bases 8, 10, 16, 36 --- */
    check_ull("strtoull_base8", "077", 8, 63ULL, 0, 3);
    check_ull("strtoull_base8_stop", "778", 8, 63ULL, 0, 2);
    check_ull("strtoull_base10", "123456789012345", 10, 123456789012345ULL, 0, 15);
    check_ull("strtoull_base16_plain", "deadbeef", 16, 0xdeadbeefULL, 0, 8);
    check_ull("strtoull_base16_prefix", "0xDEADbeef", 16, 0xdeadbeefULL, 0, 10);
    check_ull("strtoull_base36", "zz", 36, 1295ULL, 0, 2);
    check_ull("strtoull_base36_upper", "1Z", 36, 71ULL, 0, 2);

    /* --- strtoull: invalid bases --- */
    check_ull("strtoull_invalid_base_1", "42", 1, 0ULL, EINVAL, 0);
    check_ull("strtoull_invalid_base_37", "42", 37, 0ULL, EINVAL, 0);
    check_ull("strtoull_invalid_base_neg1", "42", -1, 0ULL, EINVAL, 0);
    check_ull("strtoull_invalid_base_neg100", "0x1F", -100, 0ULL, EINVAL, 0);

    /* --- strtoull: boundary and overflow --- */
    check_ull("strtoull_exact_max_dec", "18446744073709551615", 10,
              RZ_ULLONG_MAX, 0, 20);
    check_ull("strtoull_exact_max_hex", "0xffffffffffffffff", 0,
              RZ_ULLONG_MAX, 0, 18);
    check_ull_overflow("strtoull_overflow_dec_plus1", "18446744073709551616", 10);
    check_ull_overflow("strtoull_overflow_dec_large", "99999999999999999999999", 10);
    check_ull_overflow("strtoull_overflow_base0_hex", "0x10000000000000000", 0);
    check_ull_overflow("strtoull_overflow_base16", "10000000000000000", 16);
    check_ull_overflow("strtoull_overflow_base36", "zzzzzzzzzzzzzzzzzzzz", 36);

    /* --- strtoull: leading whitespace, signs, no digits --- */
    check_ull("strtoull_whitespace_dec", " \t\n\v\f\r 42", 0, 42ULL, 0, 9);
    check_ull("strtoull_whitespace_hex", " \t+0x1F", 0, 31ULL, 0, 7);
    check_ull("strtoull_plus_sign", "+123", 10, 123ULL, 0, 4);
    check_ull("strtoull_minus_one", "-1", 10, RZ_ULLONG_MAX, 0, 2);
    check_ull("strtoull_minus_zero", "-0", 0, 0ULL, 0, 2);
    check_ull("strtoull_minus_hex", " -0x10", 0, (rz_ull) 0 - 16ULL, 0, 6);
    check_ull("strtoull_empty", "", 0, 0ULL, 0, 0);
    check_ull("strtoull_no_digits", "   xyz", 10, 0ULL, 0, 0);

    /* --- strtoull: NULL endptr --- */
    errno = 0;
    null_end_u = rz_test_strtoull("0x1F", (char **) 0, 0);
    if (null_end_u == 31ULL && errno == 0) {
        printf("PASS strtoull_null_endptr\n");
        g_pass++;
    } else {
        printf("FAIL strtoull_null_endptr: got=%llu errno=%d\n", null_end_u, errno);
        g_fail++;
    }

    /* --- wcstoull: base 0 auto-detection --- */
    check_wull("wcstoull_base0_hex", L"0x1F", 0, 31ULL, 0, 4);
    check_wull("wcstoull_base0_hex_upper", L"0X2a", 0, 42ULL, 0, 4);
    check_wull("wcstoull_base0_octal", L"017", 0, 15ULL, 0, 3);
    check_wull("wcstoull_base0_dec", L"42", 0, 42ULL, 0, 2);
    check_wull("wcstoull_base0_zero", L"0", 0, 0ULL, 0, 1);
    check_wull("wcstoull_base0_trailing", L"0x1Fxyz", 0, 31ULL, 0, 4);

    /* --- wcstoull: explicit bases 8, 10, 16, 36 --- */
    check_wull("wcstoull_base8", L"077", 8, 63ULL, 0, 3);
    check_wull("wcstoull_base8_stop", L"778", 8, 63ULL, 0, 2);
    check_wull("wcstoull_base10", L"123456789012345", 10, 123456789012345ULL, 0, 15);
    check_wull("wcstoull_base16_plain", L"deadbeef", 16, 0xdeadbeefULL, 0, 8);
    check_wull("wcstoull_base16_prefix", L"0xDEADbeef", 16, 0xdeadbeefULL, 0, 10);
    check_wull("wcstoull_base36", L"zz", 36, 1295ULL, 0, 2);
    check_wull("wcstoull_base36_upper", L"1Z", 36, 71ULL, 0, 2);

    /* --- wcstoull: invalid bases --- */
    check_wull("wcstoull_invalid_base_1", L"42", 1, 0ULL, EINVAL, 0);
    check_wull("wcstoull_invalid_base_37", L"42", 37, 0ULL, EINVAL, 0);
    check_wull("wcstoull_invalid_base_neg1", L"42", -1, 0ULL, EINVAL, 0);
    check_wull("wcstoull_invalid_base_neg100", L"0x1F", -100, 0ULL, EINVAL, 0);

    /* --- wcstoull: boundary and overflow --- */
    check_wull("wcstoull_exact_max_dec", L"18446744073709551615", 10,
               RZ_ULLONG_MAX, 0, 20);
    check_wull("wcstoull_exact_max_hex", L"0xffffffffffffffff", 0,
               RZ_ULLONG_MAX, 0, 18);
    check_wull_overflow("wcstoull_overflow_dec_plus1", L"18446744073709551616", 10);
    check_wull_overflow("wcstoull_overflow_dec_large", L"99999999999999999999999", 10);
    check_wull_overflow("wcstoull_overflow_base0_hex", L"0x10000000000000000", 0);
    check_wull_overflow("wcstoull_overflow_base16", L"10000000000000000", 16);
    check_wull_overflow("wcstoull_overflow_base36", L"zzzzzzzzzzzzzzzzzzzz", 36);

    /* --- wcstoull: leading whitespace, signs, no digits --- */
    check_wull("wcstoull_whitespace_dec", L" \t\n\v\f\r 42", 0, 42ULL, 0, 9);
    check_wull("wcstoull_whitespace_hex", L" \t+0x1F", 0, 31ULL, 0, 7);
    check_wull("wcstoull_plus_sign", L"+123", 10, 123ULL, 0, 4);
    check_wull("wcstoull_minus_one", L"-1", 10, RZ_ULLONG_MAX, 0, 2);
    check_wull("wcstoull_minus_zero", L"-0", 0, 0ULL, 0, 2);
    check_wull("wcstoull_minus_hex", L" -0x10", 0, (rz_ull) 0 - 16ULL, 0, 6);
    check_wull("wcstoull_empty", L"", 0, 0ULL, 0, 0);
    check_wull("wcstoull_no_digits", L"   xyz", 10, 0ULL, 0, 0);

    /* --- wcstoull: NULL endptr --- */
    errno = 0;
    null_end_wu = rz_test_wcstoull(L"0x1F", (wchar_t **) 0, 0);
    if (null_end_wu == 31ULL && errno == 0) {
        printf("PASS wcstoull_null_endptr\n");
        g_pass++;
    } else {
        printf("FAIL wcstoull_null_endptr: got=%llu errno=%d\n", null_end_wu, errno);
        g_fail++;
    }

    /* --- strtoll / wcstoll sanity checks --- */
    check_ll("strtoll_base0_hex", "0x1F", 0, 31LL, 0, 4);
    check_ll("strtoll_base0_octal", "017", 0, 15LL, 0, 3);
    check_ll("strtoll_base0_neg", " -42", 0, -42LL, 0, 4);
    check_ll("strtoll_invalid_base", "42", 1, 0LL, EINVAL, 0);
    check_wll("wcstoll_base0_hex", L"0x1F", 0, 31LL, 0, 4);
    check_wll("wcstoll_base0_octal", L"017", 0, 15LL, 0, 3);
    check_wll("wcstoll_base0_neg", L" -42", 0, -42LL, 0, 4);
    check_wll("wcstoll_invalid_base", L"42", 37, 0LL, EINVAL, 0);

    printf("SUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
