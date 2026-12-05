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
 * The Original Code is RetroZilla GCC MMX JPEG acceleration unit.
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
 * Runtime-gated by CPUID leaf 1 EDX bit 23 and rz_jpeg_mmx_pref. */

#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jdct.h"

static int gRzJpegHasMMX = -1;
static int gRzJpegMMXPref = 1;

void
rz_jpeg_set_mmx_enabled(int enabled)
{
  gRzJpegMMXPref = enabled ? 1 : 0;
}

int
rz_jpeg_mmx_enabled(void)
{
  if (!gRzJpegMMXPref) {
    return 0;
  }
  if (gRzJpegHasMMX < 0) {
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
    gRzJpegHasMMX = (edx & (1u << 23)) ? 1 : 0;
#else
    gRzJpegHasMMX = 0;
#endif
  }
  return gRzJpegHasMMX;
}

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86)) && defined(__MMX__) && (BITS_IN_JSAMPLE == 8)
#include <mmintrin.h>

/* 16-bit signed cosine table for 8-point IDCT, scaled by 16384 * sqrt(2) / 2:
 *   C(k, n) = round(16384 * c(n) * cos((2k+1)*n*pi/16))
 * where c(0) = 1/sqrt(8) -> 16384/sqrt(8) = 5793,
 *       c(n>0) = 1/2      -> 16384/2 * cos(...)
 * Using scale = 16384 / sqrt(2) = 11585 for pass1/pass2 orthonormal IDCT:
 *   c0 = 11585 * 1/sqrt(2) = 8192  (exact 2^13!)
 *   For n > 0: 11585 * cos(m*pi/16):
 *     m=1: 11362, m=2: 10703, m=3: 9633, m=4: 8192,
 *     m=5:  6436, m=6:  4433, m=7: 2260
 * Then 1D IDCT = (sum_n x[n] * T[k][n]) / 16384 (exact orthonormal / sqrt(2))
 * Two passes divide by 16384 * 16384 / 2 = 2^27? Wait:
 * Standard 2D IDCT factor is (1/4) * sum_u sum_v c(u)c(v) X(u,v) cos...
 * With c(0)=1/sqrt(2), c(n>0)=1, each 1D pass has factor 1/2:
 *   T0 = round(16384 * 0.5 / sqrt(2)) = 5793  (actually 16384 * cos(4*pi/16) * 0.5? No!)
 * Let's use exact 14-bit scaled factors:
 *   1D orthonormal IDCT: y[k] = (1/2) * sum_n alpha(n) * x[n] * cos((2k+1)*n*pi/16)
 *   where alpha(0) = 1/sqrt(2) = 0.70710678, alpha(n>0) = 1.0.
 *   Multiply by 2^14 (16384):
 *     W0 = round(16384 * 0.5 * 0.70710678) = 5793
 *     W1 = round(16384 * 0.5 * cos(1*pi/16)) = 8035
 *     W2 = round(16384 * 0.5 * cos(2*pi/16)) = 7568
 *     W3 = round(16384 * 0.5 * cos(3*pi/16)) = 6811
 *     W4 = round(16384 * 0.5 * cos(4*pi/16)) = 5793
 *     W5 = round(16384 * 0.5 * cos(5*pi/16)) = 4551
 *     W6 = round(16384 * 0.5 * cos(6*pi/16)) = 3135
 *     W7 = round(16384 * 0.5 * cos(7*pi/16)) = 1598
 * Pass 1 shifts right by 11 (keeps 3 fractional bits -> PASS1_BITS = 3).
 * Pass 2 shifts right by 14 + 3 = 17 with rounding (+65536), then adds 128 and saturates! */

#define W0  5793
#define W1  8035
#define W2  7568
#define W3  6811
#define W4  5793
#define W5  4551
#define W6  3135
#define W7  1598

static const short sEvenCoefs[4][4] = {
  {  W0,  W2,  W4,  W6 }, /* k=0, 7 */
  {  W0,  W6, -W4, -W2 }, /* k=1, 6 */
  {  W0, -W6, -W4,  W2 }, /* k=2, 5 */
  {  W0, -W2,  W4, -W6 }  /* k=3, 4 */
};

static const short sOddCoefs[4][4] = {
  {  W1,  W3,  W5,  W7 }, /* k=0, -k=7 */
  {  W3, -W7, -W1, -W5 }, /* k=1, -k=6 */
  {  W5, -W1,  W7,  W3 }, /* k=2, -k=5 */
  {  W7, -W5,  W3, -W1 }  /* k=3, -k=4 */
};

static __inline__ int
rz_mmx_hadd2(__m64 v)
{
  __m64 hi;
  hi = _mm_srli_si64(v, 32);
  return _mm_cvtsi64_si32(_mm_add_pi32(v, hi));
}

void
rz_jpeg_idct_islow_mmx(j_decompress_ptr cinfo,
                       jpeg_component_info *compptr,
                       JCOEFPTR coef_block,
                       JSAMPARRAY output_buf,
                       JDIMENSION output_col)
{
  short ws[64];
  ISLOW_MULT_TYPE *quantptr;
  int r;
  int c;
  __m64 ce0, ce1, ce2, ce3;
  __m64 co0, co1, co2, co3;
  __m64 c128;
  __m64 zero;

  (void)cinfo;
  quantptr = (ISLOW_MULT_TYPE *)compptr->dct_table;

  ce0 = *(const __m64 *)sEvenCoefs[0];
  ce1 = *(const __m64 *)sEvenCoefs[1];
  ce2 = *(const __m64 *)sEvenCoefs[2];
  ce3 = *(const __m64 *)sEvenCoefs[3];
  co0 = *(const __m64 *)sOddCoefs[0];
  co1 = *(const __m64 *)sOddCoefs[1];
  co2 = *(const __m64 *)sOddCoefs[2];
  co3 = *(const __m64 *)sOddCoefs[3];

  /* Pass 1: rows -> transposed into ws[col*8 + row] with 3 fractional bits */
  for (r = 0; r < 8; r++) {
    const short *in = coef_block + r * 8;
    const ISLOW_MULT_TYPE *q = quantptr + r * 8;
    if ((in[1] | in[2] | in[3] | in[4] | in[5] | in[6] | in[7]) == 0) {
      short dc = (short)((((int)in[0] * (int)q[0]) * W0 + 1024) >> 11);
      ws[0 * 8 + r] = dc;
      ws[1 * 8 + r] = dc;
      ws[2 * 8 + r] = dc;
      ws[3 * 8 + r] = dc;
      ws[4 * 8 + r] = dc;
      ws[5 * 8 + r] = dc;
      ws[6 * 8 + r] = dc;
      ws[7 * 8 + r] = dc;
      continue;
    }
    {
      short ev[4];
      short od[4];
      __m64 ve;
      __m64 vo;
      int e0, e1, e2, e3;
      int o0, o1, o2, o3;

      ev[0] = (short)((int)in[0] * (int)q[0]);
      ev[1] = (short)((int)in[2] * (int)q[2]);
      ev[2] = (short)((int)in[4] * (int)q[4]);
      ev[3] = (short)((int)in[6] * (int)q[6]);
      od[0] = (short)((int)in[1] * (int)q[1]);
      od[1] = (short)((int)in[3] * (int)q[3]);
      od[2] = (short)((int)in[5] * (int)q[5]);
      od[3] = (short)((int)in[7] * (int)q[7]);

      ve = *(const __m64 *)ev;
      vo = *(const __m64 *)od;

      e0 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce0));
      e1 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce1));
      e2 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce2));
      e3 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce3));

      o0 = rz_mmx_hadd2(_mm_madd_pi16(vo, co0));
      o1 = rz_mmx_hadd2(_mm_madd_pi16(vo, co1));
      o2 = rz_mmx_hadd2(_mm_madd_pi16(vo, co2));
      o3 = rz_mmx_hadd2(_mm_madd_pi16(vo, co3));

      ws[0 * 8 + r] = (short)((e0 + o0 + 1024) >> 11);
      ws[7 * 8 + r] = (short)((e0 - o0 + 1024) >> 11);
      ws[1 * 8 + r] = (short)((e1 + o1 + 1024) >> 11);
      ws[6 * 8 + r] = (short)((e1 - o1 + 1024) >> 11);
      ws[2 * 8 + r] = (short)((e2 + o2 + 1024) >> 11);
      ws[5 * 8 + r] = (short)((e2 - o2 + 1024) >> 11);
      ws[3 * 8 + r] = (short)((e3 + o3 + 1024) >> 11);
      ws[4 * 8 + r] = (short)((e3 - o3 + 1024) >> 11);
    }
  }

  /* Pass 2: columns (now contiguous in ws[c*8..c*8+7]) -> output_buf */
  c128 = _mm_set1_pi16(128);
  zero = _mm_setzero_si64();

  for (c = 0; c < 8; c++) {
    const short *col = ws + c * 8;
    short ev[4];
    short od[4];
    __m64 ve;
    __m64 vo;
    int e0, e1, e2, e3;
    int o0, o1, o2, o3;
    short out0[4];
    short out1[4];
    __m64 p0, p1, packed;
    unsigned char bytes[8];

    ev[0] = col[0];
    ev[1] = col[2];
    ev[2] = col[4];
    ev[3] = col[6];
    od[0] = col[1];
    od[1] = col[3];
    od[2] = col[5];
    od[3] = col[7];

    ve = *(const __m64 *)ev;
    vo = *(const __m64 *)od;

    e0 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce0));
    e1 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce1));
    e2 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce2));
    e3 = rz_mmx_hadd2(_mm_madd_pi16(ve, ce3));

    o0 = rz_mmx_hadd2(_mm_madd_pi16(vo, co0));
    o1 = rz_mmx_hadd2(_mm_madd_pi16(vo, co1));
    o2 = rz_mmx_hadd2(_mm_madd_pi16(vo, co2));
    o3 = rz_mmx_hadd2(_mm_madd_pi16(vo, co3));

    out0[0] = (short)((e0 + o0 + 65536) >> 17);
    out0[1] = (short)((e1 + o1 + 65536) >> 17);
    out0[2] = (short)((e2 + o2 + 65536) >> 17);
    out0[3] = (short)((e3 + o3 + 65536) >> 17);
    out1[0] = (short)((e3 - o3 + 65536) >> 17);
    out1[1] = (short)((e2 - o2 + 65536) >> 17);
    out1[2] = (short)((e1 - o1 + 65536) >> 17);
    out1[3] = (short)((e0 - o0 + 65536) >> 17);

    p0 = _mm_add_pi16(*(const __m64 *)out0, c128);
    p1 = _mm_add_pi16(*(const __m64 *)out1, c128);
    packed = _mm_packs_pu16(p0, p1);
    *(__m64 *)bytes = packed;

    output_buf[0][output_col + c] = bytes[0];
    output_buf[1][output_col + c] = bytes[1];
    output_buf[2][output_col + c] = bytes[2];
    output_buf[3][output_col + c] = bytes[3];
    output_buf[4][output_col + c] = bytes[4];
    output_buf[5][output_col + c] = bytes[5];
    output_buf[6][output_col + c] = bytes[6];
    output_buf[7][output_col + c] = bytes[7];
  }

  (void)zero;
  _mm_empty();
}

void
rz_jpeg_ycc_rgb_convert_mmx(JSAMPROW inptr0,
                            JSAMPROW inptr1,
                            JSAMPROW inptr2,
                            JSAMPROW outptr,
                            JDIMENSION num_cols)
{
  JDIMENSION col;
  __m64 zero;
  __m64 c128;
  __m64 kCrR;
  __m64 kCbB;
  __m64 kCbG;
  __m64 kCrG;

  zero = _mm_setzero_si64();
  c128 = _mm_set1_pi16(128);
  /* Exact 14-bit fixed point multipliers used with (val << 2) and pmulhw:
   *   (x * 4 * K) >> 16 = x * (K / 16384) */
  kCrR = _mm_set1_pi16(22970);   /*  1.40200 * 16384 */
  kCbB = _mm_set1_pi16(29032);   /*  1.77200 * 16384 */
  kCbG = _mm_set1_pi16(-5638);   /* -0.34414 * 16384 */
  kCrG = _mm_set1_pi16(-11700);  /* -0.71414 * 16384 */

  col = 0;
  for (; col + 4 <= num_cols; col += 4) {
    unsigned int y32;
    unsigned int cb32;
    unsigned int cr32;
    __m64 yw;
    __m64 cbw;
    __m64 crw;
    __m64 rw;
    __m64 gw;
    __m64 bw;
    unsigned int rb;
    unsigned int gb;
    unsigned int bb;

    y32 = *(const unsigned int *)(inptr0 + col);
    cb32 = *(const unsigned int *)(inptr1 + col);
    cr32 = *(const unsigned int *)(inptr2 + col);

    yw = _mm_unpacklo_pi8(_mm_cvtsi32_si64((int)y32), zero);
    cbw = _mm_slli_pi16(_mm_sub_pi16(_mm_unpacklo_pi8(_mm_cvtsi32_si64((int)cb32), zero), c128), 2);
    crw = _mm_slli_pi16(_mm_sub_pi16(_mm_unpacklo_pi8(_mm_cvtsi32_si64((int)cr32), zero), c128), 2);

    rw = _mm_add_pi16(yw, _mm_mulhi_pi16(crw, kCrR));
    bw = _mm_add_pi16(yw, _mm_mulhi_pi16(cbw, kCbB));
    gw = _mm_add_pi16(yw, _mm_add_pi16(_mm_mulhi_pi16(cbw, kCbG),
                                       _mm_mulhi_pi16(crw, kCrG)));

    rb = (unsigned int)_mm_cvtsi64_si32(_mm_packs_pu16(rw, zero));
    gb = (unsigned int)_mm_cvtsi64_si32(_mm_packs_pu16(gw, zero));
    bb = (unsigned int)_mm_cvtsi64_si32(_mm_packs_pu16(bw, zero));

    outptr[RGB_RED]   = (JSAMPLE)(rb & 0xFFu);
    outptr[RGB_GREEN] = (JSAMPLE)(gb & 0xFFu);
    outptr[RGB_BLUE]  = (JSAMPLE)(bb & 0xFFu);
    outptr += RGB_PIXELSIZE;

    outptr[RGB_RED]   = (JSAMPLE)((rb >> 8) & 0xFFu);
    outptr[RGB_GREEN] = (JSAMPLE)((gb >> 8) & 0xFFu);
    outptr[RGB_BLUE]  = (JSAMPLE)((bb >> 8) & 0xFFu);
    outptr += RGB_PIXELSIZE;

    outptr[RGB_RED]   = (JSAMPLE)((rb >> 16) & 0xFFu);
    outptr[RGB_GREEN] = (JSAMPLE)((gb >> 16) & 0xFFu);
    outptr[RGB_BLUE]  = (JSAMPLE)((bb >> 16) & 0xFFu);
    outptr += RGB_PIXELSIZE;

    outptr[RGB_RED]   = (JSAMPLE)((rb >> 24) & 0xFFu);
    outptr[RGB_GREEN] = (JSAMPLE)((gb >> 24) & 0xFFu);
    outptr[RGB_BLUE]  = (JSAMPLE)((bb >> 24) & 0xFFu);
    outptr += RGB_PIXELSIZE;
  }

  _mm_empty();

  /* Tail pixels (< 4) */
  for (; col < num_cols; col++) {
    int y;
    int cb;
    int cr;
    int r;
    int g;
    int b;

    y = (int)inptr0[col];
    cb = (int)inptr1[col] - 128;
    cr = (int)inptr2[col] - 128;

    r = y + ((cr * 22970 + 8192) >> 14);
    g = y + ((cb * -5638 + cr * -11700 + 8192) >> 14);
    b = y + ((cb * 29032 + 8192) >> 14);

    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;

    outptr[RGB_RED] = (JSAMPLE)r;
    outptr[RGB_GREEN] = (JSAMPLE)g;
    outptr[RGB_BLUE] = (JSAMPLE)b;
    outptr += RGB_PIXELSIZE;
  }
}

#endif
