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
 * The Original Code is RetroZilla scalar reference nsBlender kernels.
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

/* Portable strict C89 scalar reference kernels for nsBlender.
 * Always compiled on every platform and compiler (including VC6 SP5) and
 * serves as the guaranteed fallback tier + parity reference. */

#include "prtypes.h"
#include <string.h>

void
RZ_BlendSingleImage_Scalar(PRUint32 aOpacity256,
                           PRInt32 aNumLines,
                           PRInt32 aNumBytes,
                           const PRUint8 *aSImage,
                           PRUint8 *aDImage,
                           PRInt32 aSLSpan,
                           PRInt32 aDLSpan)
{
  PRInt32 y;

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

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    for (i = 0; i < aNumBytes; i++) {
      PRUint32 destPix;
      destPix = d2[i];
      d2[i] = (PRUint8)(destPix + ((((PRInt32)s2[i] - (PRInt32)destPix) * (PRInt32)aOpacity256) >> 8));
    }

    aSImage += aSLSpan;
    aDImage += aDLSpan;
  }
}

void
RZ_BlendDualImage_Scalar(PRUint32 aOpacity256,
                         PRInt32 aNumLines,
                         PRInt32 aNumBytes,
                         const PRUint8 *aSImage,
                         PRUint8 *aDImage,
                         const PRUint8 *aSecondSImage,
                         PRInt32 aSLSpan,
                         PRInt32 aDLSpan)
{
  PRInt32 y;

  if (aOpacity256 == 0 || aNumLines <= 0 || aNumBytes <= 0) {
    return;
  }
  if (aOpacity256 > 256) {
    aOpacity256 = 256;
  }

  for (y = 0; y < aNumLines; y++) {
    const PRUint8 *s2;
    PRUint8 *d2;
    const PRUint8 *ss2;
    PRInt32 i;

    s2 = aSImage;
    d2 = aDImage;
    ss2 = aSecondSImage;
    for (i = 0; i < aNumBytes; i++) {
      PRUint32 destPix;
      PRUint32 onBlack;
      PRUint32 onWhite;
      PRUint32 tmp;
      PRUint32 adjD;

      destPix = d2[i];
      onBlack = s2[i];
      onWhite = ss2[i];
      if (onBlack == 0 && onWhite == 255) {
        continue;
      }
      if (onBlack == onWhite) {
        d2[i] = (PRUint8)(destPix + ((((PRInt32)onBlack - (PRInt32)destPix) * (PRInt32)aOpacity256) >> 8));
        continue;
      }
      tmp = (255 + onBlack - onWhite) * destPix;
      adjD = ((tmp << 8) + tmp + 255) >> 16;
      d2[i] = (PRUint8)(destPix + ((((PRInt32)onBlack - (PRInt32)adjD) * (PRInt32)aOpacity256) >> 8));
    }

    aSImage += aSLSpan;
    aDImage += aDLSpan;
    aSecondSImage += aSLSpan;
  }
}
