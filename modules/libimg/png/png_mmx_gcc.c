/* -*- Mode: C; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1/GPL 2.0/LGPL 2.1
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * The Original Code is RetroZilla GCC MMX libpng row-filter acceleration unit.
 *
 * Contributor(s):
 *   RetroZilla Contributors
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above.
 * ***** END LICENSE BLOCK ***** */

/* Isolated MMX translation unit compiled with -mmmx ONLY on GCC x86.
 * Bit-exact PNG row unfiltering (UP, SUB, AVG, PAETH), runtime CPUID-gated. */

#define PNG_INTERNAL
#include "png.h"

static int gRzPngHasMMX = -1;
static int gRzPngMMXPref = 1;

void
rz_png_set_mmx_enabled(int enabled)
{
  gRzPngMMXPref = enabled ? 1 : 0;
}

int
rz_png_mmx_enabled(void)
{
  if (!gRzPngMMXPref) {
    return 0;
  }
  if (gRzPngHasMMX < 0) {
#if defined(__GNUC__) && defined(__i386__) && defined(__MMX__)
    unsigned int fl1 = 0;
    unsigned int fl2 = 0;
    unsigned int edx = 0;
    __asm__ __volatile__(
      "pushfl\n\t"
      "popl %0\n\t"
      "movl %0, %1\n\t"
      "xorl $0x00200000, %0\n\t"
      "pushl %0\n\t"
      "popfl\n\t"
      "pushfl\n\t"
      "popl %0\n\t"
      "pushl %1\n\t"
      "popfl\n\t"
      : "=&r"(fl1), "=&r"(fl2)
      :
      : "cc"
    );
    if ((fl1 ^ fl2) & 0x00200000u) {
      unsigned int maxLeaf = 0;
      unsigned int b = 0;
      unsigned int c = 0;
      unsigned int d = 0;
      __asm__ __volatile__(
        "xchgl %%ebx, %1\n\t"
        "cpuid\n\t"
        "xchgl %%ebx, %1\n\t"
        : "=a"(maxLeaf), "=&r"(b), "=c"(c), "=d"(d)
        : "0"(0)
      );
      if (maxLeaf >= 1) {
        unsigned int a = 1;
        __asm__ __volatile__(
          "xchgl %%ebx, %1\n\t"
          "cpuid\n\t"
          "xchgl %%ebx, %1\n\t"
          : "=a"(a), "=&r"(b), "=c"(c), "=d"(edx)
          : "0"(1)
        );
      }
    }
    gRzPngHasMMX = (edx & (1u << 23)) ? 1 : 0;
#else
    gRzPngHasMMX = 0;
#endif
  }
  return gRzPngHasMMX;
}

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86)) && defined(__MMX__)
#include <mmintrin.h>

static __inline__ __m64
rz_mmx_abs_pi16(__m64 v)
{
  __m64 mask;
  mask = _mm_srai_pi16(v, 15);
  return _mm_sub_pi16(_mm_xor_si64(v, mask), mask);
}

int
rz_png_read_filter_row_mmx(png_bytep row,
                           png_bytep prev_row,
                           png_uint_32 rowbytes,
                           png_uint_32 bpp,
                           int filter)
{
  png_uint_32 i;

  if (!rz_png_mmx_enabled()) {
    return 0;
  }

  switch (filter) {
    case PNG_FILTER_VALUE_UP:
      i = 0;
      for (; i + 8 <= rowbytes; i += 8) {
        __m64 r8;
        __m64 p8;
        r8 = *(const __m64 *)(row + i);
        p8 = *(const __m64 *)(prev_row + i);
        *(__m64 *)(row + i) = _mm_add_pi8(r8, p8);
      }
      _mm_empty();
      for (; i < rowbytes; i++) {
        row[i] = (png_byte)((row[i] + prev_row[i]) & 0xff);
      }
      return 1;

    case PNG_FILTER_VALUE_SUB:
      if (bpp == 4 && rowbytes >= 8) {
        __m64 prev;
        prev = _mm_cvtsi32_si64(*(const int *)row);
        for (i = 4; i + 4 <= rowbytes; i += 4) {
          __m64 cur;
          cur = _mm_cvtsi32_si64(*(const int *)(row + i));
          prev = _mm_add_pi8(prev, cur);
          *(int *)(row + i) = _mm_cvtsi64_si32(prev);
        }
        _mm_empty();
        for (; i < rowbytes; i++) {
          row[i] = (png_byte)((row[i] + row[i - 4]) & 0xff);
        }
        return 1;
      }
      return 0;

    case PNG_FILTER_VALUE_AVG:
      if (bpp == 4 && rowbytes >= 8) {
        __m64 zero;
        __m64 a;
        zero = _mm_setzero_si64();
        for (i = 0; i < 4; i++) {
          row[i] = (png_byte)((row[i] + (prev_row[i] >> 1)) & 0xff);
        }
        a = _mm_cvtsi32_si64(*(const int *)row);
        for (i = 4; i + 4 <= rowbytes; i += 4) {
          __m64 cur;
          __m64 b;
          __m64 aw;
          __m64 bw;
          __m64 avg;
          cur = _mm_cvtsi32_si64(*(const int *)(row + i));
          b = _mm_cvtsi32_si64(*(const int *)(prev_row + i));
          aw = _mm_unpacklo_pi8(a, zero);
          bw = _mm_unpacklo_pi8(b, zero);
          avg = _mm_packs_pu16(_mm_srli_pi16(_mm_add_pi16(aw, bw), 1), zero);
          a = _mm_add_pi8(cur, avg);
          *(int *)(row + i) = _mm_cvtsi64_si32(a);
        }
        _mm_empty();
        for (; i < rowbytes; i++) {
          row[i] = (png_byte)((row[i] + (((int)prev_row[i] + (int)row[i - 4]) >> 1)) & 0xff);
        }
        return 1;
      }
      return 0;

    case PNG_FILTER_VALUE_PAETH:
      if (bpp == 4 && rowbytes >= 8) {
        __m64 zero;
        __m64 a;
        __m64 c;
        zero = _mm_setzero_si64();
        for (i = 0; i < 4; i++) {
          row[i] = (png_byte)((row[i] + prev_row[i]) & 0xff);
        }
        a = _mm_cvtsi32_si64(*(const int *)row);
        c = _mm_cvtsi32_si64(*(const int *)prev_row);
        for (i = 4; i + 4 <= rowbytes; i += 4) {
          __m64 cur;
          __m64 b;
          __m64 aw;
          __m64 bw;
          __m64 cw;
          __m64 p;
          __m64 pc;
          __m64 pa;
          __m64 pb;
          __m64 pcc;
          __m64 mA;
          __m64 mB;
          __m64 predW;
          __m64 pred;

          cur = _mm_cvtsi32_si64(*(const int *)(row + i));
          b = _mm_cvtsi32_si64(*(const int *)(prev_row + i));

          aw = _mm_unpacklo_pi8(a, zero);
          bw = _mm_unpacklo_pi8(b, zero);
          cw = _mm_unpacklo_pi8(c, zero);

          p = _mm_sub_pi16(bw, cw);
          pc = _mm_sub_pi16(aw, cw);
          pa = rz_mmx_abs_pi16(p);
          pb = rz_mmx_abs_pi16(pc);
          pcc = rz_mmx_abs_pi16(_mm_add_pi16(p, pc));

          /* pa <= pb && pa <= pcc  <=>  !(pa > pb) && !(pa > pcc) */
          mA = _mm_or_si64(_mm_cmpgt_pi16(pa, pb), _mm_cmpgt_pi16(pa, pcc));
          /* pb <= pcc  <=>  !(pb > pcc) */
          mB = _mm_cmpgt_pi16(pb, pcc);

          /* If mA == 0 -> choose a; else if mB == 0 -> choose b; else c */
          predW = _mm_or_si64(_mm_andnot_si64(mB, bw), _mm_and_si64(mB, cw));
          predW = _mm_or_si64(_mm_andnot_si64(mA, aw), _mm_and_si64(mA, predW));

          pred = _mm_packs_pu16(predW, zero);
          a = _mm_add_pi8(cur, pred);
          c = b;
          *(int *)(row + i) = _mm_cvtsi64_si32(a);
        }
        _mm_empty();
        for (; i < rowbytes; i++) {
          int va = row[i - 4];
          int vb = prev_row[i];
          int vc = prev_row[i - 4];
          int vp = vb - vc;
          int vpc = va - vc;
          int vpa = vp < 0 ? -vp : vp;
          int vpb = vpc < 0 ? -vpc : vpc;
          int vpcc = (vp + vpc) < 0 ? -(vp + vpc) : (vp + vpc);
          int vpred = (vpa <= vpb && vpa <= vpcc) ? va : (vpb <= vpcc) ? vb : vc;
          row[i] = (png_byte)((row[i] + vpred) & 0xff);
        }
        return 1;
      }
      return 0;

    default:
      return 0;
  }
}

#else

int
rz_png_read_filter_row_mmx(png_bytep row,
                           png_bytep prev_row,
                           png_uint_32 rowbytes,
                           png_uint_32 bpp,
                           int filter)
{
  (void)row;
  (void)prev_row;
  (void)rowbytes;
  (void)bpp;
  (void)filter;
  return 0;
}

#endif
