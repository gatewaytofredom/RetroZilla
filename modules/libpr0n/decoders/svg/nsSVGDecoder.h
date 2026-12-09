/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
 *
 * ***** BEGIN LICENSE BLOCK *****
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
 * The Original Code is mozilla.org code.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2001
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef nsSVGDecoder_h__
#define nsSVGDecoder_h__

#include "imgIDecoder.h"

#include "imgIContainer.h"
#include "imgIDecoderObserver.h"
#include "gfxIImageFrame.h"
#include "imgILoad.h"

#include "nsCOMPtr.h"
#include "nsString.h"

#define NS_SVGDECODER_CID \
{ /* 4c9e2d70-7a3b-4f21-9d5e-2b6f1a8c0d53 */         \
     0x4c9e2d70,                                     \
     0x7a3b,                                         \
     0x4f21,                                         \
    {0x9d, 0x5e, 0x2b, 0x6f, 0x1a, 0x8c, 0x0d, 0x53} \
}

/*
 * nsSVGDecoder: imgIDecoder for image/svg+xml (RetroZilla card 172).
 *
 * SVG is a vector format, so the whole document has to be buffered before
 * anything can be rasterized.  WriteFrom() appends to mSource and attempts a
 * decode as soon as the buffer looks complete (closing </svg> seen); Close()
 * forces a best-effort decode of whatever arrived.
 */
class nsSVGDecoder : public imgIDecoder
{
public:
  NS_DECL_ISUPPORTS
  NS_DECL_IMGIDECODER

  nsSVGDecoder();
  virtual ~nsSVGDecoder();

  nsresult DecodeIfComplete(PRBool aForce);

  nsCOMPtr<imgIContainer> mImage;
  nsCOMPtr<gfxIImageFrame> mFrame;
  nsCOMPtr<imgILoad> mImageLoad;
  nsCOMPtr<imgIDecoderObserver> mObserver; // this is just qi'd from mRequest for speed

  nsCString mSource;
  PRUint32 mScanPos;
  PRPackedBool mDecoded;
  PRPackedBool mError;
};

#endif // nsSVGDecoder_h__
