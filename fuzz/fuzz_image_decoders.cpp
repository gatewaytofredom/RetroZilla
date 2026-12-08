/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * fuzz_image_decoders.cpp - Standalone / libFuzzer harness for Gecko image
 * decoders (libpng, libjpeg, GIF, and SVG via imgIDecoder).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nsXPCOM.h"
#include "nsCOMPtr.h"
#include "nsString.h"
#include "nsIInputStream.h"
#include "nsIComponentManager.h"
#include "nsIServiceManager.h"
#include "imgIDecoder.h"
#include "imgILoad.h"
#include "imgIDecoderObserver.h"
#include "imgIContainer.h"
#include "imgIContainerObserver.h"

class FuzzImageLoad : public imgILoad,
                      public imgIDecoderObserver
{
public:
  FuzzImageLoad() {}
  virtual ~FuzzImageLoad() {}

  NS_DECL_ISUPPORTS
  NS_DECL_IMGILOAD
  NS_DECL_IMGIDECODEROBSERVER
  NS_DECL_IMGICONTAINEROBSERVER

private:
  nsCOMPtr<imgIContainer> mImage;
};

NS_IMPL_ISUPPORTS3(FuzzImageLoad,
                   imgILoad,
                   imgIDecoderObserver,
                   imgIContainerObserver)

NS_IMETHODIMP
FuzzImageLoad::GetImage(imgIContainer** aImage)
{
  if (!aImage) return NS_ERROR_NULL_POINTER;
  *aImage = mImage;
  NS_IF_ADDREF(*aImage);
  return NS_OK;
}

NS_IMETHODIMP
FuzzImageLoad::SetImage(imgIContainer* aImage)
{
  mImage = aImage;
  return NS_OK;
}

NS_IMETHODIMP
FuzzImageLoad::GetIsMultiPartChannel(PRBool* aIsMultiPartChannel)
{
  if (!aIsMultiPartChannel) return NS_ERROR_NULL_POINTER;
  *aIsMultiPartChannel = PR_FALSE;
  return NS_OK;
}

NS_IMETHODIMP FuzzImageLoad::OnStartDecode(imgIRequest*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnStartContainer(imgIRequest*, imgIContainer*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnStartFrame(imgIRequest*, gfxIImageFrame*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnDataAvailable(imgIRequest*, gfxIImageFrame*, const nsIntRect*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnStopFrame(imgIRequest*, gfxIImageFrame*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnStopContainer(imgIRequest*, imgIContainer*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::OnStopDecode(imgIRequest*, nsresult, const PRUnichar*) { return NS_OK; }
NS_IMETHODIMP FuzzImageLoad::FrameChanged(imgIContainer*, gfxIImageFrame*, nsIntRect*) { return NS_OK; }

class FuzzByteInputStream : public nsIInputStream
{
public:
  FuzzByteInputStream(const char* aData, PRUint32 aLength)
    : mData(aData), mLength(aLength), mPos(0), mClosed(PR_FALSE) {}
  virtual ~FuzzByteInputStream() {}

  NS_DECL_ISUPPORTS
  NS_DECL_NSIINPUTSTREAM

private:
  const char* mData;
  PRUint32 mLength;
  PRUint32 mPos;
  PRBool mClosed;
};

NS_IMPL_ISUPPORTS1(FuzzByteInputStream, nsIInputStream)

NS_IMETHODIMP
FuzzByteInputStream::Close(void)
{
  mClosed = PR_TRUE;
  return NS_OK;
}

NS_IMETHODIMP
FuzzByteInputStream::Available(PRUint32* _retval)
{
  if (!_retval) return NS_ERROR_NULL_POINTER;
  *_retval = mClosed ? 0 : (mLength - mPos);
  return NS_OK;
}

NS_IMETHODIMP
FuzzByteInputStream::Read(char* aBuf, PRUint32 aCount, PRUint32* _retval)
{
  if (!aBuf || !_retval) return NS_ERROR_INVALID_ARG;
  if (mClosed || mPos >= mLength) {
    *_retval = 0;
    return NS_OK;
  }
  PRUint32 avail = mLength - mPos;
  PRUint32 toRead = aCount < avail ? aCount : avail;
  memcpy(aBuf, mData + mPos, toRead);
  mPos += toRead;
  *_retval = toRead;
  return NS_OK;
}

NS_IMETHODIMP
FuzzByteInputStream::ReadSegments(nsWriteSegmentFun aWriter,
                                  void* aClosure,
                                  PRUint32 aCount,
                                  PRUint32* _retval)
{
  if (!aWriter || !_retval) return NS_ERROR_INVALID_ARG;
  if (mClosed || mPos >= mLength) {
    *_retval = 0;
    return NS_OK;
  }
  PRUint32 avail = mLength - mPos;
  PRUint32 toRead = aCount < avail ? aCount : avail;
  PRUint32 written = 0;
  nsresult rv = aWriter(this, aClosure, mData + mPos, 0, toRead, &written);
  if (NS_SUCCEEDED(rv)) {
    mPos += written;
    *_retval = written;
  } else {
    *_retval = 0;
  }
  return NS_OK;
}

NS_IMETHODIMP
FuzzByteInputStream::IsNonBlocking(PRBool* _retval)
{
  if (!_retval) return NS_ERROR_NULL_POINTER;
  *_retval = PR_FALSE;
  return NS_OK;
}

static PRBool g_xpcom_inited = PR_FALSE;

static PRBool
EnsureXPCOM()
{
  if (!g_xpcom_inited) {
    nsresult rv = NS_InitXPCOM2(nsnull, nsnull, nsnull);
    if (NS_FAILED(rv)) {
      return PR_FALSE;
    }
    g_xpcom_inited = PR_TRUE;
  }
  return PR_TRUE;
}

static const char*
SelectDecoderContract(const unsigned char* data, size_t size)
{
  static const char* const kContracts[4] = {
    "@mozilla.org/image/decoder;2?type=image/png",
    "@mozilla.org/image/decoder;2?type=image/jpeg",
    "@mozilla.org/image/decoder;2?type=image/gif",
    "@mozilla.org/image/decoder;2?type=image/svg+xml"
  };

  if (size >= 4 && data[0] == 0x89 && data[1] == 'P' &&
      data[2] == 'N' && data[3] == 'G') {
    return kContracts[0];
  }
  if (size >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
    return kContracts[1];
  }
  if (size >= 4 && data[0] == 'G' && data[1] == 'I' &&
      data[2] == 'F' && data[3] == '8') {
    return kContracts[2];
  }
  if (size >= 4 && (memcmp(data, "<svg", 4) == 0 ||
                    memcmp(data, "<?xm", 4) == 0)) {
    return kContracts[3];
  }
  return kContracts[data[0] & 3];
}

extern "C" int
LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  if (!data || size == 0 || size > 262144) {
    return 0;
  }
  if (!EnsureXPCOM()) {
    return 0;
  }

  const char* contract = SelectDecoderContract(data, size);
  nsresult rv = NS_OK;
  nsCOMPtr<imgIDecoder> decoder = do_CreateInstance(contract, &rv);
  if (NS_FAILED(rv) || !decoder) {
    return 0;
  }

  nsCOMPtr<imgILoad> load = new FuzzImageLoad();
  nsCOMPtr<nsIInputStream> stream = new FuzzByteInputStream(
    NS_REINTERPRET_CAST(const char*, data),
    NS_STATIC_CAST(PRUint32, size));
  if (!load || !stream) {
    return 0;
  }

  rv = decoder->Init(load);
  if (NS_SUCCEEDED(rv)) {
    PRUint32 remaining = NS_STATIC_CAST(PRUint32, size);
    while (remaining > 0) {
      PRUint32 written = 0;
      rv = decoder->WriteFrom(stream, remaining, &written);
      if (NS_FAILED(rv) || written == 0) {
        break;
      }
      remaining -= written;
    }
    decoder->Flush();
    decoder->Close();
  }

  return 0;
}

#ifndef LIBFUZZER
static int
run_file(const char* path)
{
  FILE* fp = fopen(path, "rb");
  if (!fp) {
    fprintf(stderr, "fuzz_image_decoders: failed to open %s\n", path);
    return 1;
  }
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return 1;
  }
  long fsize = ftell(fp);
  if (fsize < 0 || fseek(fp, 0, SEEK_SET) != 0) {
    fclose(fp);
    return 1;
  }
  unsigned char* buf = (unsigned char*)malloc((size_t)fsize + 1);
  if (!buf) {
    fclose(fp);
    return 1;
  }
  size_t nread = fread(buf, 1, (size_t)fsize, fp);
  fclose(fp);

  LLVMFuzzerTestOneInput(buf, nread);
  free(buf);
  return 0;
}

int
main(int argc, char** argv)
{
  int rc = 0;
  if (argc < 2) {
    unsigned char buf[65536];
    size_t n = fread(buf, 1, sizeof(buf), stdin);
    LLVMFuzzerTestOneInput(buf, n);
  } else {
    int i;
    for (i = 1; i < argc; i++) {
      if (run_file(argv[i]) != 0) {
        rc = 1;
      }
    }
  }
  if (g_xpcom_inited) {
    NS_ShutdownXPCOM(nsnull);
    g_xpcom_inited = PR_FALSE;
  }
  return rc;
}
#endif
