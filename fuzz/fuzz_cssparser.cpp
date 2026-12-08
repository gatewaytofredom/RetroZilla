/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * fuzz_cssparser.cpp - Standalone / libFuzzer harness for Gecko CSS parser
 * (nsCSSParser and extracted nsCSSParser*.cpp TUs).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef XP_UNIX
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "nsXPCOM.h"
#include "nsCOMPtr.h"
#include "nsString.h"
#include "nsILocalFile.h"
#include "nsIUnicharInputStream.h"
#include "nsICSSParser.h"
#include "nsICSSStyleSheet.h"
#include "nsICSSStyleRule.h"
#include "nsISupportsArray.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsIComponentManager.h"
#include "nsIServiceManager.h"

class FuzzUnicharInputStream : public nsIUnicharInputStream
{
public:
  FuzzUnicharInputStream(const nsAString& aData)
    : mData(aData), mPos(0), mClosed(PR_FALSE) {}
  virtual ~FuzzUnicharInputStream() {}

  NS_DECL_ISUPPORTS
  NS_DECL_NSIUNICHARINPUTSTREAM

private:
  nsString mData;
  PRUint32 mPos;
  PRBool mClosed;
};

NS_IMPL_ISUPPORTS1(FuzzUnicharInputStream, nsIUnicharInputStream)

NS_IMETHODIMP
FuzzUnicharInputStream::Read(PRUnichar* aBuf, PRUint32 aCount, PRUint32* _retval)
{
  if (!aBuf || !_retval) {
    return NS_ERROR_INVALID_ARG;
  }
  if (mClosed || mPos >= mData.Length()) {
    *_retval = 0;
    return NS_OK;
  }
  PRUint32 avail = mData.Length() - mPos;
  PRUint32 toRead = aCount < avail ? aCount : avail;
  memcpy(aBuf, mData.get() + mPos, toRead * sizeof(PRUnichar));
  mPos += toRead;
  *_retval = toRead;
  return NS_OK;
}

NS_IMETHODIMP
FuzzUnicharInputStream::ReadSegments(nsWriteUnicharSegmentFun aWriter,
                                     void* aClosure,
                                     PRUint32 aCount,
                                     PRUint32* _retval)
{
  if (!aWriter || !_retval) {
    return NS_ERROR_INVALID_ARG;
  }
  if (mClosed || mPos >= mData.Length()) {
    *_retval = 0;
    return NS_OK;
  }
  PRUint32 avail = mData.Length() - mPos;
  PRUint32 toRead = aCount < avail ? aCount : avail;
  PRUint32 written = 0;
  nsresult rv = aWriter(this, aClosure, mData.get() + mPos, 0, toRead, &written);
  if (NS_SUCCEEDED(rv)) {
    mPos += written;
    *_retval = written;
  } else {
    *_retval = 0;
  }
  return NS_OK;
}

NS_IMETHODIMP
FuzzUnicharInputStream::ReadString(PRUint32 aCount, nsAString& aString, PRUint32* _retval)
{
  if (!_retval) {
    return NS_ERROR_INVALID_ARG;
  }
  if (mClosed || mPos >= mData.Length()) {
    aString.Truncate();
    *_retval = 0;
    return NS_OK;
  }
  PRUint32 avail = mData.Length() - mPos;
  PRUint32 toRead = aCount < avail ? aCount : avail;
  aString.Assign(mData.get() + mPos, toRead);
  mPos += toRead;
  *_retval = toRead;
  return NS_OK;
}

NS_IMETHODIMP
FuzzUnicharInputStream::Close(void)
{
  mClosed = PR_TRUE;
  return NS_OK;
}

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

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
          "fuzz_cssparser: fatal: %s failed (bin_dir=\"%s\" [%s], %s, rv=0x%08x). "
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
EnsureXPCOM()
{
  if (g_xpcom_inited) {
    return;
  }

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

  nsCOMPtr<nsICSSParser> probe =
    do_CreateInstance("@mozilla.org/content/css-parser;1", &rv);
  if (NS_FAILED(rv) || !probe) {
    FailInit("component lookup", g_bin_dir, binDirSource,
             "@mozilla.org/content/css-parser;1", rv);
  }

  g_xpcom_inited = PR_TRUE;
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
  if (!data || size == 0 || size > 131072) {
    return 0;
  }
  EnsureXPCOM();

  nsresult rv = NS_OK;
  nsCOMPtr<nsICSSParser> parser =
    do_CreateInstance("@mozilla.org/content/css-parser;1", &rv);
  if (NS_FAILED(rv) || !parser) {
    FailInit("component lookup", g_bin_dir, "runtime",
             "@mozilla.org/content/css-parser;1", rv);
  }

  nsCOMPtr<nsIURI> uri;
  NS_NewURI(getter_AddRefs(uri), NS_LITERAL_CSTRING("about:blank"));

  nsString cssText;
  cssText.AppendWithConversion(NS_REINTERPRET_CAST(const char*, data),
                               NS_STATIC_CAST(PRInt32, size));

  nsCOMPtr<nsIUnicharInputStream> stream = new FuzzUnicharInputStream(cssText);
  if (stream) {
    nsICSSStyleSheet* rawSheet = nsnull;
    rv = parser->Parse(stream, uri, uri, 1, rawSheet);
    if (NS_SUCCEEDED(rv) && rawSheet) {
      NS_RELEASE(rawSheet);
    }
  }

  nsCOMPtr<nsICSSStyleRule> styleRule;
  parser->ParseStyleAttribute(cssText, uri, uri, getter_AddRefs(styleRule));

  nscolor color = 0;
  parser->ParseColorString(cssText, uri, 1, PR_TRUE, &color);

  return 0;
}

#ifndef LIBFUZZER
static int
run_file(const char* path)
{
  FILE* fp = fopen(path, "rb");
  if (!fp) {
    fprintf(stderr, "fuzz_cssparser: failed to open %s\n", path);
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
