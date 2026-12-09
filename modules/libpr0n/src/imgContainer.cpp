/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*-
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
 *   Stuart Parmenter <pavlov@netscape.com>
 *   Chris Saari <saari@netscape.com>
 *   Asko Tontti <atontti@cc.hut.fi>
 *   Arron Mogge <paper@animecity.nu>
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

#include "nsComponentManagerUtils.h"
#include "nsServiceManagerUtils.h"
#include "nsIPrefBranch.h"
#include "nsIPrefService.h"
#include "nsIStringStream.h"
#include "nsAutoPtr.h"
#include "nsVoidArray.h"
#include "nsHardwareCaps.h"

#include "imgIDecoder.h"
#include "imgIDecoderObserver.h"
#include "imgILoad.h"
#include "imgContainer.h"

NS_IMPL_ISUPPORTS2(imgContainer, imgIContainer, nsIProperties)

/* RetroZilla (cards 059 & 082): Firefox MemShrink-style discardable decoded
   image surfaces with true LRU eviction and transparent on-demand re-decode.
   Tracks total decoded frame bytes across all imgContainers and discards
   oldest off-screen bitmaps when the decoded budget (12 MB in Low-RAM mode,
   96 MB otherwise, overridable via image.mem.max_decoded_mb) is exceeded or
   on "memory-pressure". */
static PRUint32 gRZDecodedBytes = 0;
static PRUint32 gRZMemCapBytes = 96u * 1024u * 1024u;
static PRBool   gRZDiscardableEnabled = PR_TRUE;
static PRBool   gRZPrefsLoaded = PR_FALSE;
static nsVoidArray gRZContainerList;

/* Only retain compressed bytes when decoded surface >= 64 KB and >= 3x raw size. */
static const PRUint32 kRZMinDiscardableDecodedBytes = 64u * 1024u;
static const PRUint32 kRZMaxDiscardableSourceBytes  = 2u * 1024u * 1024u;

static PRUint32
RZFrameBytes(gfxIImageFrame *aFrame)
{
  PRInt32 w = 0, h = 0;
  if (!aFrame)
    return 0;
  aFrame->GetWidth(&w);
  aFrame->GetHeight(&h);
  if (w <= 0 || h <= 0)
    return 0;
  PRUint32 uw = (PRUint32)w;
  PRUint32 uh = (PRUint32)h;
  if (uw > PR_UINT32_MAX / 4u / uh)
    return PR_UINT32_MAX;
  return uw * uh * 4u;   /* 32bpp ARGB worst case */
}

static void
RZAddDecodedBytes(PRUint32 aBytes)
{
  if (aBytes > PR_UINT32_MAX - gRZDecodedBytes)
    gRZDecodedBytes = PR_UINT32_MAX;
  else
    gRZDecodedBytes += aBytes;
}

static void
RZReadMemPrefs(void)
{
  nsCOMPtr<nsIPrefBranch> prefs;
  PRInt32 mb = 0;
  PRBool disc = PR_TRUE;

  if (gRZPrefsLoaded)
    return;
  gRZPrefsLoaded = PR_TRUE;

  /* Auto default: 12 MB on <= 192 MB Low-RAM systems, 96 MB otherwise. */
  gRZMemCapBytes = RZ_IsLowRAMMode()
                     ? (12u * 1024u * 1024u)
                     : (96u * 1024u * 1024u);

  prefs = do_GetService("@mozilla.org/preferences-service;1");
  if (prefs) {
    if (NS_SUCCEEDED(prefs->GetIntPref("image.mem.max_decoded_mb", &mb)) && mb > 0)
      gRZMemCapBytes = (PRUint32)mb * 1024u * 1024u;
    if (NS_SUCCEEDED(prefs->GetBoolPref("image.mem.discardable", &disc)))
      gRZDiscardableEnabled = disc;
  }
}

/* Move container to tail of gRZContainerList (MRU position). */
static void
RZTouchLRU(imgContainer *aC)
{
  PRInt32 count = gRZContainerList.Count();
  if (count > 0 && gRZContainerList.ElementAt(count - 1) == aC)
    return;
  PRInt32 idx = gRZContainerList.IndexOf(aC);
  if (idx >= 0) {
    gRZContainerList.RemoveElementAt(idx);
  }
  gRZContainerList.AppendElement(aC);
}

static void
RZUnregister(imgContainer *aC)
{
  gRZContainerList.RemoveElement(aC);
}

static void
RZAccountAndEvict(imgContainer *aJustAdded)
{
  RZReadMemPrefs();
  if (gRZDecodedBytes <= gRZMemCapBytes)
    return;

  /* Pass 1: prefer discarding LRU containers that have compressed source data
     (so they re-decode transparently with zero visual loss). */
  PRInt32 i = 0;
  while (gRZDecodedBytes > gRZMemCapBytes && i < gRZContainerList.Count()) {
    imgContainer *c = (imgContainer *) gRZContainerList.ElementAt(i);
    if (c == aJustAdded || c->RZIsReDecoding() || !c->RZHasSourceData()) {
      ++i;
      continue;
    }
    gRZContainerList.RemoveElementAt(i);
    c->RZEvictFrame();
  }

  /* Pass 2: if still over hard cap, fall back to LRU eviction of non-discardable
     containers (original card 059 safety valve). */
  i = 0;
  while (gRZDecodedBytes > gRZMemCapBytes && i < gRZContainerList.Count()) {
    imgContainer *c = (imgContainer *) gRZContainerList.ElementAt(i);
    if (c == aJustAdded || c->RZIsReDecoding()) {
      ++i;
      continue;
    }
    gRZContainerList.RemoveElementAt(i);
    c->RZEvictFrame();
  }
}

/* Minimal synchronous imgILoad + imgIDecoderObserver used for on-demand re-decode. */
class RZReDecodeLoad : public imgILoad, public imgIDecoderObserver
{
public:
  NS_DECL_ISUPPORTS

  RZReDecodeLoad() {}
  virtual ~RZReDecodeLoad() {}

  NS_IMETHOD GetImage(imgIContainer **aImage) {
    *aImage = mImage;
    NS_IF_ADDREF(*aImage);
    return NS_OK;
  }
  NS_IMETHOD SetImage(imgIContainer *aImage) {
    mImage = aImage;
    return NS_OK;
  }
  NS_IMETHOD GetIsMultiPartChannel(PRBool *aIsMultiPartChannel) {
    *aIsMultiPartChannel = PR_FALSE;
    return NS_OK;
  }

  /* imgIDecoderObserver / imgIContainerObserver stubs */
  NS_IMETHOD OnStartRequest(imgIRequest *aRequest) { return NS_OK; }
  NS_IMETHOD OnStartDecode(imgIRequest *aRequest) { return NS_OK; }
  NS_IMETHOD OnStartContainer(imgIRequest *aRequest, imgIContainer *aContainer) {
    if (!mImage && aContainer)
      mImage = aContainer;
    return NS_OK;
  }
  NS_IMETHOD OnStartFrame(imgIRequest *aRequest, gfxIImageFrame *aFrame) { return NS_OK; }
  NS_IMETHOD OnDataAvailable(imgIRequest *aRequest, gfxIImageFrame *aFrame, const nsIntRect *aRect) { return NS_OK; }
  NS_IMETHOD OnStopFrame(imgIRequest *aRequest, gfxIImageFrame *aFrame) { return NS_OK; }
  NS_IMETHOD OnStopContainer(imgIRequest *aRequest, imgIContainer *aContainer) { return NS_OK; }
  NS_IMETHOD OnStopDecode(imgIRequest *aRequest, nsresult status, const PRUnichar *statusArg) { return NS_OK; }
  NS_IMETHOD OnStopRequest(imgIRequest *aRequest, PRBool aIsLastPart) { return NS_OK; }
  NS_IMETHOD FrameChanged(imgIContainer *aContainer, gfxIImageFrame *aNewFrame, nsIntRect *aDirtyRect) { return NS_OK; }

  imgIContainer *PeekImage() const { return mImage.get(); }

private:
  nsCOMPtr<imgIContainer> mImage;
};

NS_IMPL_ISUPPORTS3(RZReDecodeLoad, imgILoad, imgIDecoderObserver, imgIContainerObserver)

/* static */ PRBool
imgContainer::RZIsDiscardableEnabled(void)
{
  RZReadMemPrefs();
  return gRZDiscardableEnabled;
}

/* static */ void
imgContainer::RZAttachSource(imgIContainer *aImage,
                             const nsACString &aMimeType,
                             const nsCString &aSourceData)
{
  if (!aImage || aSourceData.IsEmpty() || aMimeType.IsEmpty())
    return;
  if (!RZIsDiscardableEnabled())
    return;
  if (aSourceData.Length() > kRZMaxDiscardableSourceBytes)
    return;

  /* Verify aImage is one of our live imgContainers in gRZContainerList
     (avoids touching imgContainerGIF or custom containers). */
  PRInt32 count = gRZContainerList.Count();
  PRInt32 i;
  for (i = count - 1; i >= 0; --i) {
    imgContainer *c = (imgContainer *) gRZContainerList.ElementAt(i);
    if (NS_STATIC_CAST(imgIContainer *, c) == aImage) {
      PRUint32 decBytes = RZFrameBytes(c->mFrame);
      if (decBytes >= kRZMinDiscardableDecodedBytes &&
          decBytes >= aSourceData.Length() * 3u) {
        c->mSourceMimeType = aMimeType;
        c->mSourceData = aSourceData;
      }
      return;
    }
  }
}

/* static */ void
imgContainer::RZDiscardAllDiscardable(void)
{
  PRInt32 i = 0;
  while (i < gRZContainerList.Count()) {
    imgContainer *c = (imgContainer *) gRZContainerList.ElementAt(i);
    if (c->RZHasSourceData() && !c->RZIsReDecoding()) {
      gRZContainerList.RemoveElementAt(i);
      c->RZEvictFrame();
    } else {
      ++i;
    }
  }
}

void
imgContainer::RZEvictFrame()
{
  if (mFrame) {
    PRUint32 bytes = RZFrameBytes(mFrame);
    if (gRZDecodedBytes >= bytes)
      gRZDecodedBytes -= bytes;
    else
      gRZDecodedBytes = 0;
    mFrame = nsnull;
  }
}

PRBool
imgContainer::RZReDecode()
{
  if (mReDecoding || mSourceData.IsEmpty() || mSourceMimeType.IsEmpty())
    return PR_FALSE;

  mReDecoding = PR_TRUE;

  nsCAutoString conid(NS_LITERAL_CSTRING("@mozilla.org/image/decoder;2?type=") + mSourceMimeType);
  nsCOMPtr<imgIDecoder> decoder = do_CreateInstance(conid.get());
  nsCOMPtr<nsIStringInputStream> memStr =
    do_CreateInstance("@mozilla.org/io/string-input-stream;1");

  if (decoder && memStr) {
    nsRefPtr<RZReDecodeLoad> loader = new RZReDecodeLoad();
    if (loader &&
        NS_SUCCEEDED(memStr->ShareData(mSourceData.get(), mSourceData.Length())) &&
        NS_SUCCEEDED(decoder->Init(NS_STATIC_CAST(imgILoad *, loader.get())))) {
      PRUint32 wrote = 0;
      nsresult rv = decoder->WriteFrom(memStr, mSourceData.Length(), &wrote);
      decoder->Flush();
      decoder->Close();

      if (NS_SUCCEEDED(rv)) {
        imgIContainer *tmpContainer = loader->PeekImage();
        if (tmpContainer) {
          nsCOMPtr<gfxIImageFrame> newFrame;
          if (NS_SUCCEEDED(tmpContainer->GetCurrentFrame(getter_AddRefs(newFrame))) && newFrame) {
            tmpContainer->Clear();
            mFrame = newFrame;
            RZAddDecodedBytes(RZFrameBytes(mFrame));
            RZTouchLRU(this);
            RZAccountAndEvict(this);
          }
        }
      }
    }
  }

  mReDecoding = PR_FALSE;
  return (mFrame != nsnull) ? PR_TRUE : PR_FALSE;
}

//******************************************************************************
imgContainer::imgContainer() :
  mSize(0,0),
  mFrame(nsnull),
  mReDecoding(PR_FALSE)
{
  mProperties = do_CreateInstance("@mozilla.org/properties;1");
}

//******************************************************************************
imgContainer::~imgContainer()
{
  RZEvictFrame();
  RZUnregister(this);
  mSourceData.Truncate();
  mSourceMimeType.Truncate();
}

//******************************************************************************
/* void init (in PRIn32 aWidth, in PRInt32 aHeight, in imgIContainerObserver aObserver); */
NS_IMETHODIMP imgContainer::Init(PRInt32 aWidth, PRInt32 aHeight, imgIContainerObserver *aObserver)
{
  if (aWidth <= 0 || aHeight <= 0) {
    NS_WARNING("error - negative image size\n");
    return NS_ERROR_FAILURE;
  }

  mSize.SizeTo(aWidth, aHeight);

  return NS_OK;
}

//******************************************************************************
/* readonly attribute gfx_format preferredAlphaChannelFormat; */
NS_IMETHODIMP imgContainer::GetPreferredAlphaChannelFormat(gfx_format *aFormat)
{
  NS_ASSERTION(aFormat, "imgContainer::GetPreferredAlphaChannelFormat; Invalid Arg");
  if (!aFormat)
    return NS_ERROR_INVALID_ARG;

  /* default.. platform's should probably overwrite this */
  *aFormat = gfxIFormats::RGB_A8;
  return NS_OK;
}

//******************************************************************************
/* readonly attribute PRInt32 width; */
NS_IMETHODIMP imgContainer::GetWidth(PRInt32 *aWidth)
{
  NS_ASSERTION(aWidth, "imgContainer::GetWidth; Invalid Arg");
  if (!aWidth)
    return NS_ERROR_INVALID_ARG;

  *aWidth = mSize.width;
  return NS_OK;
}

//******************************************************************************
/* readonly attribute PRInt32 height; */
NS_IMETHODIMP imgContainer::GetHeight(PRInt32 *aHeight)
{
  NS_ASSERTION(aHeight, "imgContainer::GetHeight; Invalid Arg");
  if (!aHeight)
    return NS_ERROR_INVALID_ARG;

  *aHeight = mSize.height;
  return NS_OK;
}

//******************************************************************************
/* readonly attribute gfxIImageFrame currentFrame; */
NS_IMETHODIMP imgContainer::GetCurrentFrame(gfxIImageFrame **aCurrentFrame)
{
  NS_ASSERTION(aCurrentFrame, "imgContainer::GetCurrentFrame; Invalid Arg");
  if (!aCurrentFrame)
    return NS_ERROR_INVALID_POINTER;

  if (!mFrame && !mSourceData.IsEmpty()) {
    RZReDecode();
  }

  if (mFrame) {
    RZTouchLRU(this);
    *aCurrentFrame = mFrame;
    NS_ADDREF(*aCurrentFrame);
    return NS_OK;
  } else {
    *aCurrentFrame = nsnull;
    return NS_ERROR_FAILURE;
  }
}

//******************************************************************************
/* readonly attribute unsigned long numFrames; */
NS_IMETHODIMP imgContainer::GetNumFrames(PRUint32 *aNumFrames)
{
  NS_ASSERTION(aNumFrames, "imgContainer::GetNumFrames; Invalid Arg");
  if (!aNumFrames)
    return NS_ERROR_INVALID_ARG;

  *aNumFrames = (mFrame || !mSourceData.IsEmpty()) ? 1 : 0;
  return NS_OK;
}

//******************************************************************************
/* gfxIImageFrame getFrameAt (in unsigned long index); */
NS_IMETHODIMP imgContainer::GetFrameAt(PRUint32 index, gfxIImageFrame **_retval)
{
  NS_ASSERTION(_retval, "imgContainer::GetFrameAt; Invalid Arg");
  if (!_retval)
    return NS_ERROR_INVALID_POINTER;

  if (index != 0)
    return NS_ERROR_FAILURE;

  if (!mFrame && !mSourceData.IsEmpty()) {
    RZReDecode();
  }

  if (!mFrame)
    return NS_ERROR_FAILURE;

  RZTouchLRU(this);
  *_retval = mFrame;
  NS_ADDREF(*_retval);
  return NS_OK;
}

//******************************************************************************
/* void appendFrame (in gfxIImageFrame item); */
NS_IMETHODIMP imgContainer::AppendFrame(gfxIImageFrame *item)
{
  NS_ASSERTION(item, "imgContainer::AppendFrame; Invalid Arg");
  if (!item)
    return NS_ERROR_INVALID_ARG;
  NS_ASSERTION(!mFrame, "imgContainer::AppendFrame; Tried to add another frame when only 1 is allowed");

  if (mFrame)
    return NS_ERROR_UNEXPECTED;

  mFrame = item;
  RZAddDecodedBytes(RZFrameBytes(item));
  RZTouchLRU(this);
  RZAccountAndEvict(this);
  return NS_OK;
}

//******************************************************************************
/* void removeFrame (in gfxIImageFrame item); */
NS_IMETHODIMP imgContainer::RemoveFrame(gfxIImageFrame *item)
{
  return NS_ERROR_NOT_IMPLEMENTED;
}

//******************************************************************************
/* void endFrameDecode (in gfxIImageFrame item, in unsigned long timeout); */
NS_IMETHODIMP imgContainer::EndFrameDecode(PRUint32 aFrameNum, PRUint32 aTimeout)
{
  NS_ASSERTION(aFrameNum == 0, "Received an EndFrameDecode call with an invalid frame number");

  if (aFrameNum != 0 || !mFrame)
    return NS_ERROR_UNEXPECTED;

  mFrame->SetTimeout(aTimeout);

  return NS_OK;
}

//******************************************************************************
/* void decodingComplete (); */
NS_IMETHODIMP imgContainer::DecodingComplete(void)
{
  return NS_OK;
}

//******************************************************************************
/* void clear (); */
NS_IMETHODIMP imgContainer::Clear()
{
  RZEvictFrame();
  RZUnregister(this);
  mSourceData.Truncate();
  mSourceMimeType.Truncate();
  return NS_OK;
}

//******************************************************************************
NS_IMETHODIMP imgContainer::GetAnimationMode(PRUint16 *aAnimationMode)
{
  NS_ASSERTION(aAnimationMode, "imgContainer::GetAnimationMode; Invalid Arg");
  if (!aAnimationMode)
    return NS_ERROR_INVALID_ARG;

  *aAnimationMode = kDontAnimMode;
  return NS_OK;
}

NS_IMETHODIMP imgContainer::SetAnimationMode(PRUint16 aAnimationMode)
{
  // Ignore setting of animation mode
  return NS_OK;
}

//******************************************************************************
/* void startAnimation () */
NS_IMETHODIMP imgContainer::StartAnimation()
{
  return NS_OK;
}

//******************************************************************************
/* void stopAnimation (); */
NS_IMETHODIMP imgContainer::StopAnimation()
{
  return NS_OK;
}

//******************************************************************************
/* attribute long loopCount; */
NS_IMETHODIMP imgContainer::GetLoopCount(PRInt32 *aLoopCount)
{
  return NS_ERROR_NOT_IMPLEMENTED;
}

NS_IMETHODIMP imgContainer::SetLoopCount(PRInt32 aLoopCount)
{
  return NS_ERROR_NOT_IMPLEMENTED;
}

//******************************************************************************
/* void resetAnimation (); */
NS_IMETHODIMP imgContainer::ResetAnimation()
{
  return NS_ERROR_NOT_IMPLEMENTED;
}
