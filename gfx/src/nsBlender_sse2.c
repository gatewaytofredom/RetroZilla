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
 * The Original Code is RetroZilla SSE2 nsBlender acceleration unit.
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

/* Isolated SSE2 translation unit compiled with -msse2 ONLY on GCC x86/x86_64.
 * Always called strictly behind the runtime OS-gated RZ_CPU_ISA_SSE2 check
 * inside RZGfxKernelOps (nsRZKernelDispatch.cpp). Zero emms required. */

#include "prtypes.h"
#include <string.h>

extern void RZ_BlendSingleImage_Scalar(PRUint32 aOpacity256,
                                       PRInt32 aNumLines,
                                       PRInt32 aNumBytes,
                                       const PRUint8 *aSImage,
                                       PRUint8 *aDImage,
                                       PRInt32 aSLSpan,
                                       PRInt32 aDLSpan);

extern void RZ_BlendDualImage_Scalar(PRUint32 aOpacity256,
                                     PRInt32 aNumLines,
                                     PRInt32 aNumBytes,
                                     const PRUint8 *aSImage,
                                     PRUint8 *aDImage,
                                     const PRUint8 *aSecondSImage,
                                     PRInt32 aSLSpan,
                                     PRInt32 aDLSpan);

#if defined(_WIN32) || defined(__MINGW32__) || defined(_MSC_VER)
#define RZ_SSE2_EXPORT __declspec(dllexport)
#else
#define RZ_SSE2_EXPORT
#endif

#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__)) && defined(__SSE2__)
#include <emmintrin.h>

RZ_SSE2_EXPORT void
RZ_BlendSingleImage_SSE2(PRUint32 aOpacity256,
                         PRInt32 aNumLines,
                         PRInt32 aNumBytes,
                         const PRUint8 *aSImage,
                         PRUint8 *aDImage,
                         PRInt32 aSLSpan,
                         PRInt32 aDLSpan)
{
  PRInt32 y;
  __m128i zero;
  __m128i pW;
  __m128i invPW;

  if (aOpacity256 == 0 || aNumLines <= 0 || aNumBytes <= 0) {
    return;
  }
  if (aOpacity256 >= 256) {
    for (y = 0; y < aNumLines; y++) {
      memcpy(aDImage, aSImage, (size_t)aNumBytes);
      aSImage += aSLSpan;
      aDImage += aDLSpan;
    }
    return;
  }

  zero = _mm_setzero_si128();
  pW = _mm_set1_epi16((short)aOpacity256);
  invPW = _mm_set1_epi16((short)(256 - aOpacity256));

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    i = 0;

    /* Blend 16 bytes per iteration:
     *   out = (D * (256 - P) + S * P) >> 8
     * Max sum = 255 * 256 = 65280 <= 65535 (unsigned 16-bit, zero overflow).
     * Exact bit-for-bit match to scalar and MMX. */
    for (; i + 16 <= aNumBytes; i += 16) {
      __m128i s16;
      __m128i d16;
      __m128i sLo;
      __m128i sHi;
      __m128i dLo;
      __m128i dHi;
      __m128i rLo;
      __m128i rHi;

      s16 = _mm_loadu_si128((const __m128i *)(s2 + i));
      d16 = _mm_loadu_si128((const __m128i *)(d2 + i));

      sLo = _mm_unpacklo_epi8(s16, zero);
      sHi = _mm_unpackhi_epi8(s16, zero);
      dLo = _mm_unpacklo_epi8(d16, zero);
      dHi = _mm_unpackhi_epi8(d16, zero);

      rLo = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(dLo, invPW),
                                         _mm_mullo_epi16(sLo, pW)), 8);
      rHi = _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(dHi, invPW),
                                         _mm_mullo_epi16(sHi, pW)), 8);

      _mm_storeu_si128((__m128i *)(d2 + i), _mm_packus_epi16(rLo, rHi));
    }

    for (; i < aNumBytes; i++) {
      PRUint32 destPix;
      destPix = d2[i];
      d2[i] = (PRUint8)(destPix + ((((PRInt32)s2[i] - (PRInt32)destPix) * (PRInt32)aOpacity256) >> 8));
    }

    aSImage += aSLSpan;
    aDImage += aDLSpan;
  }
}

RZ_SSE2_EXPORT void
RZ_BlendDualImage_SSE2(PRUint32 aOpacity256,
                       PRInt32 aNumLines,
                       PRInt32 aNumBytes,
                       const PRUint8 *aSImage,
                       PRUint8 *aDImage,
                       const PRUint8 *aSecondSImage,
                       PRInt32 aSLSpan,
                       PRInt32 aDLSpan)
{
  PRInt32 y;
  __m128i zero;
  __m128i ones;
  __m128i ff16;
  __m128i pW;
  __m128i invPW;

  if (aOpacity256 == 0 || aNumLines <= 0 || aNumBytes <= 0) {
    return;
  }
  if (aOpacity256 > 256) {
    aOpacity256 = 256;
  }

  zero = _mm_setzero_si128();
  ones = _mm_set1_epi16(1);
  ff16 = _mm_set1_epi8((char)0xFF);
  pW = _mm_set1_epi16((short)aOpacity256);
  invPW = _mm_set1_epi16((short)(256 - aOpacity256));

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    const PRUint8 *ss2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    ss2 = aSecondSImage;
    i = 0;

    /* Branchless 8-byte dual-buffer blend matching MMX and scalar bit-for-bit:
     *   alpha = 255 - max(0, T - S)
     *   adjD  = (alpha * D + 1 + ((alpha * D) >> 8)) >> 8  (FAST_DIVIDE_BY_255)
     *   out   = (D * (256 - P) + max(0, D - adjD) * P + S * P) >> 8 */
    for (; i + 8 <= aNumBytes; i += 8) {
      __m128i s8;
      __m128i t8;
      __m128i d8;
      __m128i sW;
      __m128i dW;
      __m128i alpha8;
      __m128i aW;
      __m128i prod;
      __m128i adjD;
      __m128i term1;
      __m128i term2;
      __m128i term3;
      __m128i sum;
      __m128i res;

      s8 = _mm_loadl_epi64((const __m128i *)(s2 + i));
      t8 = _mm_loadl_epi64((const __m128i *)(ss2 + i));

      /* Fast-skip 8 fully-transparent bytes without touching destination RAM */
      if ((_mm_movemask_epi8(_mm_cmpeq_epi8(s8, zero)) & 0xFF) == 0xFF &&
          (_mm_movemask_epi8(_mm_cmpeq_epi8(t8, ff16)) & 0xFF) == 0xFF) {
        continue;
      }

      d8 = _mm_loadl_epi64((const __m128i *)(d2 + i));
      sW = _mm_unpacklo_epi8(s8, zero);
      dW = _mm_unpacklo_epi8(d8, zero);

      /* Fast-path 8 fully-opaque bytes (S == T) without alpha recovery */
      if ((_mm_movemask_epi8(_mm_cmpeq_epi8(s8, t8)) & 0xFF) == 0xFF) {
        sum = _mm_add_epi16(_mm_mullo_epi16(dW, invPW),
                            _mm_mullo_epi16(sW, pW));
        res = _mm_packus_epi16(_mm_srli_epi16(sum, 8), zero);
        _mm_storel_epi64((__m128i *)(d2 + i), res);
        continue;
      }

      alpha8 = _mm_subs_epu8(ff16, _mm_subs_epu8(t8, s8));
      aW = _mm_unpacklo_epi8(alpha8, zero);

      prod = _mm_mullo_epi16(aW, dW);
      adjD = _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(prod, ones),
                                          _mm_srli_epi16(prod, 8)), 8);

      term1 = _mm_mullo_epi16(dW, invPW);
      term2 = _mm_mullo_epi16(_mm_subs_epu16(dW, adjD), pW);
      term3 = _mm_mullo_epi16(sW, pW);

      sum = _mm_adds_epu16(_mm_adds_epu16(term1, term2), term3);
      res = _mm_packus_epi16(_mm_srli_epi16(sum, 8), zero);
      _mm_storel_epi64((__m128i *)(d2 + i), res);
    }

    for (; i < aNumBytes; i++) {
      PRUint32 destPix;
      PRUint32 onBlack;
      PRUint32 onWhite;
      PRUint32 tmp;
      PRUint32 adjD;

      destPix = d2[i];
      onBlack = s2[i];
      onWhite = ss2[i];
      tmp = (255 + onBlack - onWhite) * destPix;
      adjD = ((tmp << 8) + tmp + 255) >> 16;
      d2[i] = (PRUint8)(destPix + ((((PRInt32)onBlack - (PRInt32)adjD) * (PRInt32)aOpacity256) >> 8));
    }

    aSImage += aSLSpan;
    aDImage += aDLSpan;
    aSecondSImage += aSLSpan;
  }
}

#else

void
RZ_BlendSingleImage_SSE2(PRUint32 aOpacity256,
                         PRInt32 aNumLines,
                         PRInt32 aNumBytes,
                         const PRUint8 *aSImage,
                         PRUint8 *aDImage,
                         PRInt32 aSLSpan,
                         PRInt32 aDLSpan)
{
  RZ_BlendSingleImage_Scalar(aOpacity256, aNumLines, aNumBytes,
                             aSImage, aDImage, aSLSpan, aDLSpan);
}

RZ_SSE2_EXPORT void
RZ_BlendDualImage_SSE2(PRUint32 aOpacity256,
                       PRInt32 aNumLines,
                       PRInt32 aNumBytes,
                       const PRUint8 *aSImage,
                       PRUint8 *aDImage,
                       const PRUint8 *aSecondSImage,
                       PRInt32 aSLSpan,
                       PRInt32 aDLSpan)
{
  RZ_BlendDualImage_Scalar(aOpacity256, aNumLines, aNumBytes,
                           aSImage, aDImage, aSecondSImage,
                           aSLSpan, aDLSpan);
}

#endif
