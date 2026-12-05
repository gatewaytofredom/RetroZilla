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
 * The Original Code is RetroZilla MMX alpha compositing helper.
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

/* Isolated MMX translation unit: compiled with -mmmx ONLY on GCC x86.
 * Always called behind runtime CPUID + gfx.mmx.enabled gate (RZ_IsMMXEnabled). */

#include "prtypes.h"

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86)) && defined(__MMX__)
#include <mmintrin.h>

void
RZ_DrawComposited24_MMX(unsigned char *aBits,
                        PRInt32 aTargetRowBytes,
                        const PRUint8 *aImageRGB,
                        PRUint32 aStrideRGB,
                        const PRUint8 *aImageAlpha,
                        PRUint32 aStrideAlpha,
                        int aWidth,
                        int aHeight)
{
  int y;
  int x;
  __m64 zero;
  __m64 ones;

  zero = _mm_setzero_si64();
  ones = _mm_set1_pi16(1);

  for (y = 0; y < aHeight; y++) {
    unsigned char *targetRow;
    const PRUint8 *imageRow;
    const PRUint8 *alphaRow;

    targetRow = aBits + y * aTargetRowBytes;
    imageRow = aImageRGB + y * aStrideRGB;
    alphaRow = aImageAlpha + y * aStrideAlpha;

    for (x = 0; x < aWidth; x++, targetRow += 3, imageRow += 3, alphaRow++) {
      unsigned int alpha;
      alpha = *alphaRow;

      if (alpha == 0) {
        continue;
      }
      if (alpha == 255) {
        targetRow[0] = imageRow[0];
        targetRow[1] = imageRow[1];
        targetRow[2] = imageRow[2];
        continue;
      }

      /* Pack BGR into 32-bit int and blend all 3 channels in parallel via MMX.
       * Formula matches FAST_DIVIDE_BY_255(bg*(255-a) + fg*a):
       *   v = bg*(255-a) + fg*a  (0..65025, fits unsigned 16-bit)
       *   res = (v + 1 + (v >> 8)) >> 8  (exact match to ((v<<8)+v+255)>>16) */
      {
        PRUint32 bgPx;
        PRUint32 fgPx;
        PRUint32 outPx;
        __m64 bgW;
        __m64 fgW;
        __m64 aW;
        __m64 iaW;
        __m64 v;
        __m64 vHi;
        __m64 res;

        bgPx = (PRUint32)targetRow[0] |
               ((PRUint32)targetRow[1] << 8) |
               ((PRUint32)targetRow[2] << 16);
        fgPx = (PRUint32)imageRow[0] |
               ((PRUint32)imageRow[1] << 8) |
               ((PRUint32)imageRow[2] << 16);

        bgW = _mm_unpacklo_pi8(_mm_cvtsi32_si64((int)bgPx), zero);
        fgW = _mm_unpacklo_pi8(_mm_cvtsi32_si64((int)fgPx), zero);
        aW = _mm_set1_pi16((short)alpha);
        iaW = _mm_set1_pi16((short)(255 - alpha));

        v = _mm_add_pi16(_mm_mullo_pi16(bgW, iaW), _mm_mullo_pi16(fgW, aW));
        vHi = _mm_srli_pi16(v, 8);
        res = _mm_srli_pi16(_mm_add_pi16(_mm_add_pi16(v, ones), vHi), 8);
        outPx = (PRUint32)_mm_cvtsi64_si32(_mm_packs_pu16(res, zero));

        targetRow[0] = (unsigned char)(outPx & 0xFFu);
        targetRow[1] = (unsigned char)((outPx >> 8) & 0xFFu);
        targetRow[2] = (unsigned char)((outPx >> 16) & 0xFFu);
      }
    }
  }

  _mm_empty();
}

#else

/* Scalar fallback for VC6 / non-x86 builds */
void
RZ_DrawComposited24_MMX(unsigned char *aBits,
                        PRInt32 aTargetRowBytes,
                        const PRUint8 *aImageRGB,
                        PRUint32 aStrideRGB,
                        const PRUint8 *aImageAlpha,
                        PRUint32 aStrideAlpha,
                        int aWidth,
                        int aHeight)
{
  int y;
  int x;

  for (y = 0; y < aHeight; y++) {
    unsigned char *targetRow;
    const PRUint8 *imageRow;
    const PRUint8 *alphaRow;

    targetRow = aBits + y * aTargetRowBytes;
    imageRow = aImageRGB + y * aStrideRGB;
    alphaRow = aImageAlpha + y * aStrideAlpha;

    for (x = 0; x < aWidth; x++, targetRow += 3, imageRow += 3, alphaRow++) {
      unsigned int alpha;
      unsigned int inv;
      unsigned int tmp0;
      unsigned int tmp1;
      unsigned int tmp2;

      alpha = *alphaRow;
      if (alpha == 0) {
        continue;
      }
      if (alpha == 255) {
        targetRow[0] = imageRow[0];
        targetRow[1] = imageRow[1];
        targetRow[2] = imageRow[2];
        continue;
      }
      inv = 255 - alpha;
      tmp0 = targetRow[0] * inv + imageRow[0] * alpha;
      tmp1 = targetRow[1] * inv + imageRow[1] * alpha;
      tmp2 = targetRow[2] * inv + imageRow[2] * alpha;
      targetRow[0] = (unsigned char)(((tmp0 << 8) + tmp0 + 255) >> 16);
      targetRow[1] = (unsigned char)(((tmp1 << 8) + tmp1 + 255) >> 16);
      targetRow[2] = (unsigned char)(((tmp2 << 8) + tmp2 + 255) >> 16);
    }
  }
}

#endif
