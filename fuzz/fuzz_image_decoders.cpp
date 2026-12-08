/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * fuzz_image_decoders.cpp - Standalone / libFuzzer harness for Gecko image
 * decoders (libpng, libjpeg, GIF, and SVG via imgIDecoder).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef XP_UNIX
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if defined(__linux__) || defined(XP_LINUX)
#include <dlfcn.h>
#endif

#include "nsXPCOM.h"
#include "nsCOMPtr.h"
#include "nsString.h"
#include "nsILocalFile.h"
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

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

static const char* const kDecoderContracts[4] = {
  "@mozilla.org/image/decoder;2?type=image/png",
  "@mozilla.org/image/decoder;2?type=image/jpeg",
  "@mozilla.org/image/decoder;2?type=image/gif",
  "@mozilla.org/image/decoder;2?type=image/svg+xml"
};

static PRBool g_xpcom_inited = PR_FALSE;
static char g_bin_dir[PATH_MAX] = "";

static PRBool
HasComponentsDir(const char* aDir)
{
#ifdef XP_UNIX
  if (!aDir || !aDir[0]) {
    return PR_FALSE;
  }
  nsCAutoString compPath(aDir);
  compPath.Append("/components");
  struct stat st;
  if (stat(compPath.get(), &st) == 0 && S_ISDIR(st.st_mode)) {
    return PR_TRUE;
  }
#else
  (void)aDir;
#endif
  return PR_FALSE;
}

static void
ResolveBinDir(nsCString& aOutDir, const char** aOutSource)
{
  const char* envHome = getenv("MOZILLA_FIVE_HOME");
  if (envHome && envHome[0] != '\0') {
#ifdef XP_UNIX
    char resolved[PATH_MAX];
    if (realpath(envHome, resolved)) {
      aOutDir.Assign(resolved);
    } else {
      aOutDir.Assign(envHome);
    }
#else
    aOutDir.Assign(envHome);
#endif
    *aOutSource = "MOZILLA_FIVE_HOME";
    return;
  }

  nsCAutoString exeDir;
#if defined(__linux__) || defined(XP_LINUX)
  char exePath[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
  if (len > 0) {
    exePath[len] = '\0';
    char* slash = strrchr(exePath, '/');
    if (slash && slash > exePath) {
      *slash = '\0';
      exeDir.Assign(exePath);
    } else if (slash == exePath) {
      exeDir.Assign("/");
    }
  }
  if (!exeDir.IsEmpty() && HasComponentsDir(exeDir.get())) {
    aOutDir.Assign(exeDir);
    *aOutSource = "/proc/self/exe";
    return;
  }
#endif

#ifdef RZ_FUZZ_DEFAULT_BIN_DIR
  if (RZ_FUZZ_DEFAULT_BIN_DIR[0] != '\0') {
#ifdef XP_UNIX
    char resolvedDefault[PATH_MAX];
    if (realpath(RZ_FUZZ_DEFAULT_BIN_DIR, resolvedDefault)) {
      aOutDir.Assign(resolvedDefault);
    } else {
      aOutDir.Assign(RZ_FUZZ_DEFAULT_BIN_DIR);
    }
#else
    aOutDir.Assign(RZ_FUZZ_DEFAULT_BIN_DIR);
#endif
    *aOutSource = "RZ_FUZZ_DEFAULT_BIN_DIR";
    return;
  }
#endif

  if (!exeDir.IsEmpty()) {
    aOutDir.Assign(exeDir);
    *aOutSource = "/proc/self/exe";
    return;
  }

  aOutDir.Truncate();
  *aOutSource = "none";
}

static void
FailInit(const char* aStep, const char* aBinDir, const char* aSource,
         const char* aDetail, nsresult aRv)
{
  fprintf(stderr,
          "fuzz_image_decoders: fatal: %s failed (bin_dir=\"%s\" [%s], %s, rv=0x%08x). "
          "Set MOZILLA_FIVE_HOME to a valid RetroZilla dist/bin directory.\n",
          aStep,
          (aBinDir && aBinDir[0]) ? aBinDir : "<unset>",
          aSource ? aSource : "unknown",
          aDetail ? aDetail : "unknown",
          NS_STATIC_CAST(unsigned int, aRv));
  fflush(stderr);
  abort();
}

static void
EnsureGTK()
{
#if defined(__linux__) || defined(XP_LINUX)
  static PRBool sGtkInited = PR_FALSE;
  if (sGtkInited) {
    return;
  }
  sGtkInited = PR_TRUE;
  void* gtkLib = dlopen("libgtk-x11-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
  if (!gtkLib) {
    return;
  }
  typedef int (*GtkInitCheckFn)(int*, char***);
  GtkInitCheckFn initCheck =
    NS_REINTERPRET_CAST(GtkInitCheckFn, dlsym(gtkLib, "gtk_init_check"));
  if (initCheck) {
    int argc = 0;
    char* argv0 = nsnull;
    char** argv = &argv0;
    initCheck(&argc, &argv);
  }
#endif
}

static void
EnsureXPCOM()
{
  if (g_xpcom_inited) {
    return;
  }

  EnsureGTK();

  nsCAutoString binDirPath;
  const char* binDirSource = "none";
  ResolveBinDir(binDirPath, &binDirSource);
  if (binDirPath.IsEmpty()) {
    FailInit("bin directory lookup", "", binDirSource,
             "no bin directory found", NS_ERROR_FAILURE);
  }

  strncpy(g_bin_dir, binDirPath.get(), sizeof(g_bin_dir) - 1);
  g_bin_dir[sizeof(g_bin_dir) - 1] = '\0';

  nsCOMPtr<nsILocalFile> binDir;
  nsresult rv = NS_NewNativeLocalFile(binDirPath, PR_FALSE,
                                      getter_AddRefs(binDir));
  if (NS_FAILED(rv) || !binDir) {
    FailInit("NS_NewNativeLocalFile", g_bin_dir, binDirSource,
             "invalid bin directory path", rv);
  }

  rv = NS_InitXPCOM2(nsnull, binDir, nsnull);
  if (NS_FAILED(rv)) {
    FailInit("NS_InitXPCOM2", g_bin_dir, binDirSource,
             "XPCOM initialization failed", rv);
  }

  PRUint32 i;
  for (i = 0; i < 4; i++) {
    nsCOMPtr<imgIDecoder> probe = do_CreateInstance(kDecoderContracts[i], &rv);
    if (NS_FAILED(rv) || !probe) {
      FailInit("component lookup", g_bin_dir, binDirSource,
               kDecoderContracts[i], rv);
    }
  }

  g_xpcom_inited = PR_TRUE;
}

static const char*
SelectDecoderContract(const unsigned char* data, size_t size)
{
  if (size >= 4 && data[0] == 0x89 && data[1] == 'P' &&
      data[2] == 'N' && data[3] == 'G') {
    return kDecoderContracts[0];
  }
  if (size >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
    return kDecoderContracts[1];
  }
  if (size >= 4 && data[0] == 'G' && data[1] == 'I' &&
      data[2] == 'F' && data[3] == '8') {
    return kDecoderContracts[2];
  }
  if (size >= 4 && (memcmp(data, "<svg", 4) == 0 ||
                    memcmp(data, "<?xm", 4) == 0)) {
    return kDecoderContracts[3];
  }
  return kDecoderContracts[data[0] & 3];
}

extern "C" int
LLVMFuzzerInitialize(int* argc, char*** argv)
{
  (void)argc;
  (void)argv;
  EnsureXPCOM();
  return 0;
}

extern "C" int
LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  if (!data || size == 0 || size > 262144) {
    return 0;
  }
  EnsureXPCOM();

  const char* contract = SelectDecoderContract(data, size);
  nsresult rv = NS_OK;
  nsCOMPtr<imgIDecoder> decoder = do_CreateInstance(contract, &rv);
  if (NS_FAILED(rv) || !decoder) {
    FailInit("component lookup", g_bin_dir, "runtime", contract, rv);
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
  EnsureXPCOM();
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
