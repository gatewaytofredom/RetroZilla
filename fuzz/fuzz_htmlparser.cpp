/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * fuzz_htmlparser.cpp - Standalone / libFuzzer harness for Gecko HTML parser
 * (nsParser + CNavDTD + nsHTMLTokenizer).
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
#include "nsIParser.h"
#include "nsIDTD.h"
#include "nsIHTMLContentSink.h"
#include "nsParserCIID.h"
#include "nsIComponentManager.h"
#include "nsIServiceManager.h"

static NS_DEFINE_CID(kParserCID, NS_PARSER_CID);
static NS_DEFINE_CID(kNavDTDCID, NS_CNAVDTD_CID);

class FuzzHTMLContentSink : public nsIHTMLContentSink
{
public:
  FuzzHTMLContentSink() {}
  virtual ~FuzzHTMLContentSink() {}

  NS_DECL_ISUPPORTS

  // nsIContentSink
  NS_IMETHOD WillBuildModel(void) { return NS_OK; }
  NS_IMETHOD DidBuildModel() { return NS_OK; }
  NS_IMETHOD WillInterrupt(void) { return NS_OK; }
  NS_IMETHOD WillResume(void) { return NS_OK; }
  NS_IMETHOD SetParser(nsIParser* aParser) { return NS_OK; }
  virtual void FlushPendingNotifications(mozFlushType aType) {}
  NS_IMETHOD SetDocumentCharset(nsACString& aCharset) { return NS_OK; }
  virtual nsISupports* GetTarget() { return nsnull; }

  // nsIHTMLContentSink
  NS_IMETHOD SetTitle(const nsString& aValue) { return NS_OK; }
  NS_IMETHOD OpenHTML(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseHTML() { return NS_OK; }
  NS_IMETHOD OpenHead(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseHead() { return NS_OK; }
  NS_IMETHOD OpenBody(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseBody() { return NS_OK; }
  NS_IMETHOD OpenForm(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseForm() { return NS_OK; }
  NS_IMETHOD OpenMap(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseMap() { return NS_OK; }
  NS_IMETHOD OpenFrameset(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseFrameset() { return NS_OK; }
  NS_IMETHOD BeginContext(PRInt32 aPosition) { return NS_OK; }
  NS_IMETHOD EndContext(PRInt32 aPosition) { return NS_OK; }
  NS_IMETHOD IsEnabled(PRInt32 aTag, PRBool* aReturn) {
    if (aReturn) *aReturn = PR_TRUE;
    return NS_OK;
  }
  NS_IMETHOD WillProcessTokens(void) { return NS_OK; }
  NS_IMETHOD DidProcessTokens() { return NS_OK; }
  NS_IMETHOD WillProcessAToken(void) { return NS_OK; }
  NS_IMETHOD DidProcessAToken(void) { return NS_OK; }
  NS_IMETHOD OpenContainer(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD CloseContainer(const nsHTMLTag aTag) { return NS_OK; }
  NS_IMETHOD AddHeadContent(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD AddLeaf(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD AddComment(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD AddProcessingInstruction(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD AddDocTypeDecl(const nsIParserNode& aNode) { return NS_OK; }
  NS_IMETHOD NotifyTagObservers(nsIParserNode* aNode) { return NS_OK; }
  NS_IMETHOD_(PRBool) IsFormOnStack() { return PR_FALSE; }
};

NS_IMPL_ISUPPORTS2(FuzzHTMLContentSink, nsIHTMLContentSink, nsIContentSink)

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
          "fuzz_htmlparser: fatal: %s failed (bin_dir=\"%s\" [%s], %s, rv=0x%08x). "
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

  nsCOMPtr<nsIParser> parserProbe(do_CreateInstance(kParserCID, &rv));
  if (NS_FAILED(rv) || !parserProbe) {
    FailInit("component lookup", g_bin_dir, binDirSource,
             "NS_PARSER_CID", rv);
  }

  nsCOMPtr<nsIDTD> dtdProbe(do_CreateInstance(kNavDTDCID, &rv));
  if (NS_FAILED(rv) || !dtdProbe) {
    FailInit("component lookup", g_bin_dir, binDirSource,
             "NS_CNAVDTD_CID", rv);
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
  nsCOMPtr<nsIParser> parser(do_CreateInstance(kParserCID, &rv));
  if (NS_FAILED(rv) || !parser) {
    FailInit("component lookup", g_bin_dir, "runtime",
             "NS_PARSER_CID", rv);
  }

  nsCOMPtr<nsIDTD> dtd(do_CreateInstance(kNavDTDCID, &rv));
  if (NS_FAILED(rv) || !dtd) {
    FailInit("component lookup", g_bin_dir, "runtime",
             "NS_CNAVDTD_CID", rv);
  }

  nsCOMPtr<nsIHTMLContentSink> sink = new FuzzHTMLContentSink();
  if (!sink) {
    return 0;
  }

  nsString input;
  input.AppendWithConversion(NS_REINTERPRET_CAST(const char*, data),
                             NS_STATIC_CAST(PRInt32, size));

  parser->RegisterDTD(dtd);
  parser->SetContentSink(sink);
  parser->Parse(input, nsnull, NS_LITERAL_CSTRING("text/html"),
                PR_FALSE, PR_TRUE);
  return 0;
}

#ifndef LIBFUZZER
static int
run_file(const char* path)
{
  FILE* fp = fopen(path, "rb");
  if (!fp) {
    fprintf(stderr, "fuzz_htmlparser: failed to open %s\n", path);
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
