/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/*
 * fuzz_htmlparser.cpp - Standalone / libFuzzer harness for Gecko HTML parser
 * (nsParser + CNavDTD + nsHTMLTokenizer).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nsXPCOM.h"
#include "nsCOMPtr.h"
#include "nsString.h"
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

extern "C" int
LLVMFuzzerTestOneInput(const unsigned char* data, size_t size)
{
  if (!data || size == 0 || size > 131072) {
    return 0;
  }
  if (!EnsureXPCOM()) {
    return 0;
  }

  nsresult rv = NS_OK;
  nsCOMPtr<nsIParser> parser(do_CreateInstance(kParserCID, &rv));
  if (NS_FAILED(rv) || !parser) {
    return 0;
  }

  nsCOMPtr<nsIDTD> dtd(do_CreateInstance(kNavDTDCID, &rv));
  if (NS_FAILED(rv) || !dtd) {
    return 0;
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
