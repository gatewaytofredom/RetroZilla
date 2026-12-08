# RetroZilla Parser Fuzz Harnesses

This directory contains four standalone fuzz harnesses for RetroZilla's untrusted-input parsers, designed to build either as standalone corpus-replay binaries under GCC ASan/UBSan or as libFuzzer targets under Clang (`-DLIBFUZZER`).

## Harnesses

- `fuzz_jsparse.c`: Strict C89 harness exercising SpiderMonkey `JS_CompileScript` and `JS_NewRegExpObject` (`jsregexp`).
- `fuzz_htmlparser.cpp`: Exercises `nsParser`, `CNavDTD`, and `nsHTMLTokenizer` via `nsIParser` and a no-op `nsIHTMLContentSink`.
- `fuzz_cssparser.cpp`: Exercises `nsICSSParser` (`nsCSSParser` and extracted `nsCSSParser*.cpp` translation units) via `Parse`, `ParseStyleAttribute`, and `ParseColorString`.
- `fuzz_image_decoders.cpp`: Exercises `imgIDecoder` for `image/png` (`libpng`), `image/jpeg` (`libjpeg`), `image/gif` (`GIF`), and `image/svg+xml` (`SVG`).

## 1. Building RetroZilla with ASan, UBSan, and FrameArena Poisoning

```sh
MOZCONFIG="$PWD/mozconfig-linux-asan.txt" make -f client.mk build
git checkout -- .mozconfig.mk && rm -f .mozconfig.out
```

Recommended runtime environment variables:

```sh
export ASAN_OPTIONS="detect_leaks=0:abort_on_error=1:symbolize=1:check_initialization_order=1"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"
```

## 2. Building Standalone Corpus-Replay Binaries (GCC ASan + UBSan)

Set `OBJDIR=obj-linux-asan` (or `OBJDIR=obj-linux-release` for quick harness smoke tests):

```sh
OBJDIR=obj-linux-asan

gcc -std=c89 -pedantic -Wall -Wextra -Werror \
  -fsanitize=address,undefined -fno-omit-frame-pointer -O1 -DXP_UNIX \
  -I${OBJDIR}/dist/include/js -I${OBJDIR}/dist/include/nspr \
  fuzz/fuzz_jsparse.c -L${OBJDIR}/dist/bin -lmozjs \
  -o /tmp/fuzz_jsparse

g++ -std=gnu++98 -fno-rtti -fno-exceptions -fshort-wchar \
  -fsanitize=address,undefined -fno-omit-frame-pointer -O1 \
  -DXP_UNIX -DMOZILLA_INTERNAL_API \
  -I${OBJDIR}/dist/include/xpcom -I${OBJDIR}/dist/include/string \
  -I${OBJDIR}/dist/include/htmlparser -I${OBJDIR}/dist/include/necko \
  -I${OBJDIR}/dist/include/content -I${OBJDIR}/dist/include/nspr \
  -I${OBJDIR}/dist/include -include ${OBJDIR}/mozilla-config.h \
  fuzz/fuzz_htmlparser.cpp \
  -L${OBJDIR}/dist/bin -lxpcom -lxpcom_core -lnspr4 -lplds4 -lplc4 \
  -o /tmp/fuzz_htmlparser

g++ -std=gnu++98 -fno-rtti -fno-exceptions -fshort-wchar \
  -fsanitize=address,undefined -fno-omit-frame-pointer -O1 \
  -DXP_UNIX -DMOZILLA_INTERNAL_API \
  -I${OBJDIR}/dist/include/xpcom -I${OBJDIR}/dist/include/string \
  -I${OBJDIR}/dist/include/layout -I${OBJDIR}/dist/include/content \
  -I${OBJDIR}/dist/include/necko -I${OBJDIR}/dist/include/gfx \
  -I${OBJDIR}/dist/include/widget -I${OBJDIR}/dist/include/dom \
  -I${OBJDIR}/dist/include/locale -I${OBJDIR}/dist/include/unicharutil \
  -I${OBJDIR}/dist/include/view -I${OBJDIR}/dist/include/nspr \
  -I${OBJDIR}/dist/include -include ${OBJDIR}/mozilla-config.h \
  fuzz/fuzz_cssparser.cpp \
  -L${OBJDIR}/dist/bin -lxpcom -lxpcom_core -lnspr4 -lplds4 -lplc4 \
  -o /tmp/fuzz_cssparser

g++ -std=gnu++98 -fno-rtti -fno-exceptions -fshort-wchar \
  -fsanitize=address,undefined -fno-omit-frame-pointer -O1 \
  -DXP_UNIX -DMOZILLA_INTERNAL_API \
  -I${OBJDIR}/dist/include/xpcom -I${OBJDIR}/dist/include/string \
  -I${OBJDIR}/dist/include/imglib2 -I${OBJDIR}/dist/include/gfx \
  -I${OBJDIR}/dist/include/nspr -I${OBJDIR}/dist/include \
  -include ${OBJDIR}/mozilla-config.h \
  fuzz/fuzz_image_decoders.cpp \
  -L${OBJDIR}/dist/bin -lxpcom -lxpcom_core -lnspr4 -lplds4 -lplc4 \
  -o /tmp/fuzz_image_decoders
```

## 3. Running Corpus Replay Against `fuzz/seeds/`

```sh
export ASAN_OPTIONS="detect_leaks=0:abort_on_error=1:symbolize=1"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=1"
export LD_LIBRARY_PATH="${OBJDIR}/dist/bin"

/tmp/fuzz_jsparse fuzz/seeds/sample.js
/tmp/fuzz_htmlparser fuzz/seeds/sample.html
/tmp/fuzz_cssparser fuzz/seeds/sample.css
/tmp/fuzz_image_decoders fuzz/seeds/sample.gif fuzz/seeds/sample.svg
```

## 4. Building and Running with Clang libFuzzer

Compile with `-DLIBFUZZER -fsanitize=fuzzer,address`:

```sh
OBJDIR=obj-linux-asan

clang -std=c89 -DLIBFUZZER -fsanitize=fuzzer,address -fno-omit-frame-pointer -O1 \
  -DXP_UNIX -I${OBJDIR}/dist/include/js -I${OBJDIR}/dist/include/nspr \
  fuzz/fuzz_jsparse.c -L${OBJDIR}/dist/bin -lmozjs \
  -Wl,-rpath,"\$PWD/${OBJDIR}/dist/bin" \
  -o /tmp/fuzz_jsparse_libfuzzer

ASAN_OPTIONS=detect_leaks=0 /tmp/fuzz_jsparse_libfuzzer fuzz/seeds/ -max_len=4096
```

The same `-DLIBFUZZER -fsanitize=fuzzer,address` flags apply to `clang++` for `fuzz_htmlparser.cpp`, `fuzz_cssparser.cpp`, and `fuzz_image_decoders.cpp`.
