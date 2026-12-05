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
 * The Original Code is RetroZilla MMX nsBlender acceleration unit.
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
 * Always called behind runtime CPUID + gfx.mmx.enabled gate (RZ_IsMMXEnabled). */

#include "prtypes.h"
#include <string.h>

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86)) && defined(__MMX__)
#include <mmintrin.h>

void
RZ_BlendSingleImage_MMX(PRUint32 aOpacity256,
                        PRInt32 aNumLines,
                        PRInt32 aNumBytes,
                        const PRUint8 *aSImage,
                        PRUint8 *aDImage,
                        PRInt32 aSLSpan,
                        PRInt32 aDLSpan)
{
  PRInt32 y;
  __m64 zero;
  __m64 pW;
  __m64 invPW;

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

  zero = _mm_setzero_si64();
  pW = _mm_set1_pi16((short)aOpacity256);
  invPW = _mm_set1_pi16((short)(256 - aOpacity256));

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    i = 0;

    /* Blend 8 bytes per iteration:
     *   out = (D * (256 - P) + S * P) >> 8
     * Max sum = 255 * 256 = 65280 <= 65535 (unsigned 16-bit, zero overflow).
     * Exact bit-for-bit match to D + (((S - D) * P) >> 8). */
    for (; i + 8 <= aNumBytes; i += 8) {
      __m64 s8;
      __m64 d8;
      __m64 sLo;
      __m64 sHi;
      __m64 dLo;
      __m64 dHi;
      __m64 rLo;
      __m64 rHi;

      s8 = *(const __m64 *)(s2 + i);
      d8 = *(const __m64 *)(d2 + i);

      sLo = _mm_unpacklo_pi8(s8, zero);
      sHi = _mm_unpackhi_pi8(s8, zero);
      dLo = _mm_unpacklo_pi8(d8, zero);
      dHi = _mm_unpackhi_pi8(d8, zero);

      rLo = _mm_srli_pi16(_mm_add_pi16(_mm_mullo_pi16(dLo, invPW),
                                       _mm_mullo_pi16(sLo, pW)), 8);
      rHi = _mm_srli_pi16(_mm_add_pi16(_mm_mullo_pi16(dHi, invPW),
                                       _mm_mullo_pi16(sHi, pW)), 8);

      *(__m64 *)(d2 + i) = _mm_packs_pu16(rLo, rHi);
    }

    for (; i < aNumBytes; i++) {
      PRUint32 destPix;
      destPix = d2[i];
      d2[i] = (PRUint8)(destPix + ((((PRInt32)s2[i] - (PRInt32)destPix) * (PRInt32)aOpacity256) >> 8));
    }

    aSImage += aSLSpan;
    aDImage += aDLSpan;
  }

  _mm_empty();
}

void
RZ_BlendDualImage_MMX(PRUint32 aOpacity256,
                      PRInt32 aNumLines,
                      PRInt32 aNumBytes,
                      const PRUint8 *aSImage,
                      PRUint8 *aDImage,
                      const PRUint8 *aSecondSImage,
                      PRInt32 aSLSpan,
                      PRInt32 aDLSpan)
{
  PRInt32 y;
  __m64 zero;
  __m64 ones;
  __m64 ff8;
  __m64 pW;
  __m64 invPW;

  if (aOpacity256 == 0 || aNumLines <= 0 || aNumBytes <= 0) {
    return;
  }
  if (aOpacity256 > 256) {
    aOpacity256 = 256;
  }

  zero = _mm_setzero_si64();
  ones = _mm_set1_pi16(1);
  ff8 = _mm_set1_pi8((char)0xFF);
  pW = _mm_set1_pi16((short)aOpacity256);
  invPW = _mm_set1_pi16((short)(256 - aOpacity256));

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    const PRUint8 *ss2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    ss2 = aSecondSImage;
    i = 0;

    /* Branchless 4-byte dual-buffer blend handling transparent, opaque, and
     * semi-transparent pixels uniformly:
     *   alpha = 255 - max(0, T - S)
     *   adjD  = (alpha * D + 1 + ((alpha * D) >> 8)) >> 8  (FAST_DIVIDE_BY_255)
     *   out   = (D * (256 - P) + max(0, D - adjD) * P + S * P) >> 8 */
    for (; i + 4 <= aNumBytes; i += 4) {
      unsigned int s32;
      unsigned int t32;
      __m64 s4;
      __m64 t4;
      __m64 d4;
      __m64 alpha4;
      __m64 sW;
      __m64 dW;
      __m64 aW;
      __m64 prod;
      __m64 adjD;
      __m64 term1;
      __m64 term2;
      __m64 term3;
      __m64 sum;
      __m64 res;

      s32 = *(const unsigned int *)(s2 + i);
      t32 = *(const unsigned int *)(ss2 + i);

      /* Skip 4 fully-transparent bytes without touching destination RAM */
      if (s32 == 0u && t32 == 0xFFFFFFFFu) {
        continue;
      }

      s4 = _mm_cvtsi32_si64((int)s32);
      d4 = _mm_cvtsi32_si64(*(const int *)(d2 + i));
      sW = _mm_unpacklo_pi8(s4, zero);
      dW = _mm_unpacklo_pi8(d4, zero);

      /* Fast-path 4 fully-opaque bytes (S == T) without alpha recovery */
      if (s32 == t32) {
        sum = _mm_add_pi16(_mm_mullo_pi16(dW, invPW), _mm_mullo_pi16(sW, pW));
        res = _mm_packs_pu16(_mm_srli_pi16(sum, 8), zero);
        *(int *)(d2 + i) = _mm_cvtsi64_si32(res);
        continue;
      }

      t4 = _mm_cvtsi32_si64((int)t32);
      alpha4 = _mm_subs_pu8(ff8, _mm_subs_pu8(t4, s4));
      aW = _mm_unpacklo_pi8(alpha4, zero);

      prod = _mm_mullo_pi16(aW, dW);
      adjD = _mm_srli_pi16(_mm_add_pi16(_mm_add_pi16(prod, ones),
                                        _mm_srli_pi16(prod, 8)), 8);

      term1 = _mm_mullo_pi16(dW, invPW);
      term2 = _mm_mullo_pi16(_mm_subs_pu16(dW, adjD), pW);
      term3 = _mm_mullo_pi16(sW, pW);

      sum = _mm_adds_pu16(_mm_adds_pu16(term1, term2), term3);
      res = _mm_packs_pu16(_mm_srli_pi16(sum, 8), zero);
      *(int *)(d2 + i) = _mm_cvtsi64_si32(res);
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

  _mm_empty();
}

#else

void
RZ_BlendSingleImage_MMX(PRUint32 aOpacity256,
                        PRInt32 aNumLines,
                        PRInt32 aNumBytes,
                        const PRUint8 *aSImage,
                        PRUint8 *aDImage,
                        PRInt32 aSLSpan,
                        PRInt32 aDLSpan)
{
  PRInt32 y;
  PRInt32 i;
  for (y = 0; y < aNumLines; y++) {
    for (i = 0; i < aNumBytes; i++) {
      PRUint32 destPix = aDImage[i];
      aDImage[i] = (PRUint8)(destPix + ((((PRInt32)aSImage[i] - (PRInt32)destPix) * (PRInt32)aOpacity256) >> 8));
    }
    aSImage += aSLSpan;
    aDImage += aDLSpan;
  }
}

void
RZ_BlendDualImage_MMX(PRUint32 aOpacity256,
                      PRInt32 aNumLines,
                      PRInt32 aNumBytes,
                      const PRUint8 *aSImage,
                      PRUint8 *aDImage,
                      const PRUint8 *aSecondSImage,
                      PRInt32 aSLSpan,
                      PRInt32 aDLSpan)
{
  PRInt32 y;
  PRInt32 i;
  for (y = 0; y < aNumLines; y++) {
    for (i = 0; i < aNumBytes; i++) {
      PRUint32 destPix = aDImage[i];
      PRUint32 onBlack = aSImage[i];
      PRUint32 onWhite = aSecondSImage[i];
      PRUint32 tmp = (255 + onBlack - onWhite) * destPix;
      PRUint32 adjD = ((tmp << 8) + tmp + 255) >> 16;
      aDImage[i] = (PRUint8)(destPix + ((((PRInt32)onBlack - (PRInt32)adjD) * (PRInt32)aOpacity256) >> 8));
    }
    aSImage += aSLSpan;
    aDImage += aDLSpan;
    aSecondSImage += aSLSpan;
  }
}

#endif
