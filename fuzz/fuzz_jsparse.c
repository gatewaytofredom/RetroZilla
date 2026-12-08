/*
 * fuzz_jsparse.c - Standalone / libFuzzer harness for SpiderMonkey parser & regexp.
 * Strict C89.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "jsapi.h"

static JSClass g_global_class = {
    "global", JSCLASS_GLOBAL_FLAGS,
    JS_PropertyStub, JS_PropertyStub, JS_PropertyStub, JS_PropertyStub,
    JS_EnumerateStub, JS_ResolveStub, JS_ConvertStub, JS_FinalizeStub,
    JSCLASS_NO_OPTIONAL_MEMBERS
};

static void
quiet_error_reporter(JSContext *cx, const char *message, JSErrorReport *report)
{
    (void)cx;
    (void)message;
    (void)report;
}

static JSRuntime *g_rt = NULL;

static JSRuntime *
get_fuzz_runtime(void)
{
    if (!g_rt) {
        g_rt = JS_NewRuntime(8L * 1024L * 1024L);
    }
    return g_rt;
}

int
LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
    JSRuntime *rt;
    JSContext *cx;
    JSObject *global;
    JSScript *script;
    char *buf;
    size_t re_len;
    unsigned int re_flags;

    if (!data || size == 0 || size > 65536) {
        return 0;
    }

    rt = get_fuzz_runtime();
    if (!rt) {
        return 0;
    }

    cx = JS_NewContext(rt, 8192);
    if (!cx) {
        return 0;
    }

    JS_SetOptions(cx, JSOPTION_VAROBJFIX);
    JS_SetErrorReporter(cx, quiet_error_reporter);

    global = JS_NewObject(cx, &g_global_class, NULL, NULL);
    if (global && JS_InitStandardClasses(cx, global)) {
        /* Copy to NUL-terminated buffer for JS_NewRegExpObject safety */
        buf = (char *)malloc(size + 1);
        if (buf) {
            memcpy(buf, data, size);
            buf[size] = '\0';

            script = JS_CompileScript(cx, global, buf, size, "fuzz.js", 1);
            if (script) {
                JS_DestroyScript(cx, script);
            }

            /* Also exercise jsregexp parser with first byte as flags */
            re_flags = (unsigned int)(data[0] & 0x07);
            re_len = size > 1 ? size - 1 : size;
            (void)JS_NewRegExpObject(cx,
                                     size > 1 ? buf + 1 : buf,
                                     re_len,
                                     re_flags);

            free(buf);
        }
    }

    JS_DestroyContext(cx);
    return 0;
}

#ifndef LIBFUZZER
static int
run_file(const char *path)
{
    FILE *fp;
    long fsize;
    unsigned char *buf;
    size_t nread;

    fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "fuzz_jsparse: failed to open %s\n", path);
        return 1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 1;
    }
    fsize = ftell(fp);
    if (fsize < 0 || fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return 1;
    }
    buf = (unsigned char *)malloc((size_t)fsize + 1);
    if (!buf) {
        fclose(fp);
        return 1;
    }
    nread = fread(buf, 1, (size_t)fsize, fp);
    fclose(fp);

    LLVMFuzzerTestOneInput(buf, nread);
    free(buf);
    return 0;
}

int
main(int argc, char **argv)
{
    int i;
    int rc = 0;

    if (argc < 2) {
        unsigned char buf[65536];
        size_t n = fread(buf, 1, sizeof(buf), stdin);
        LLVMFuzzerTestOneInput(buf, n);
    } else {
        for (i = 1; i < argc; i++) {
            if (run_file(argv[i]) != 0) {
                rc = 1;
            }
        }
    }

    if (g_rt) {
        JS_DestroyRuntime(g_rt);
        g_rt = NULL;
    }
    JS_ShutDown();
    return rc;
}
#endif
