RetroZilla Standalone MMX-vs-Scalar Parity Test Harness (Card 153)
==================================================================

Files:
  test_mmx_scalar_parity.cpp  C++98 / VC6-safe parity test harness
  mmx_kernels_shim.c          C89 wrapper exposing PNG MMX force-enable hook
  standalone_inc/prtypes.h    Minimal NSPR typedef header (no objdir needed)

Kernels verified:
  1. gfx/src/nsBlender_mmx.c        RZ_BlendSingleImage_MMX     (bit-exact)
  2. gfx/src/nsBlender_mmx.c        RZ_BlendDualImage_MMX       (bit-exact)
  3. gfx/src/windows/nsImageWin_mmx.c RZ_DrawComposited24_MMX   (bit-exact)
  4. modules/libimg/png/png_mmx_gcc.c rz_png_read_filter_row_mmx
     (UP, SUB, AVG, PAETH)                                      (bit-exact)
  5. jpeg/jidct_mmx_gcc.c           rz_jpeg_ycc_rgb_convert_mmx (R/B <=1, G <=2)

Build & Run on Linux host (GCC, C++98):
  From the repository root:

  mkdir -p /tmp/rz-mmx-test
  gcc -O2 -mmmx -D_M_IX86=600 -Igfx/tests/standalone_inc \
      -c gfx/src/nsBlender_mmx.c -o /tmp/rz-mmx-test/nsBlender_mmx.o
  gcc -O2 -mmmx -D_M_IX86=600 -Igfx/tests/standalone_inc \
      -c gfx/src/windows/nsImageWin_mmx.c -o /tmp/rz-mmx-test/nsImageWin_mmx.o
  gcc -O2 -mmmx -D_M_IX86=600 -Iconfig -Igfx/tests/standalone_inc -Ijpeg \
      -c jpeg/jidct_mmx_gcc.c -o /tmp/rz-mmx-test/jidct_mmx_gcc.o
  gcc -O2 -mmmx -D_M_IX86=600 -Iconfig -Igfx/tests/standalone_inc \
      -Imodules/libimg/png -Imodules/zlib/src \
      -c gfx/tests/mmx_kernels_shim.c -o /tmp/rz-mmx-test/mmx_kernels_shim.o
  g++ -O2 -std=gnu++98 -Wall -Wextra -Igfx/tests/standalone_inc \
      gfx/tests/test_mmx_scalar_parity.cpp \
      /tmp/rz-mmx-test/*.o -o /tmp/rz-mmx-test/test_mmx_scalar_parity
  /tmp/rz-mmx-test/test_mmx_scalar_parity
  rm -rf /tmp/rz-mmx-test

CPU Dispatch, Quirk Classification, SSE2 Parity & Microbenchmark:
  mkdir -p /tmp/rz-cpu-test
  gcc -O2 -Igfx/tests/standalone_inc -c gfx/src/nsBlender_scalar.c \
      -o /tmp/rz-cpu-test/nsBlender_scalar.o
  gcc -O2 -msse2 -Igfx/tests/standalone_inc -c gfx/src/nsBlender_sse2.c \
      -o /tmp/rz-cpu-test/nsBlender_sse2.o
  g++ -O2 -std=gnu++98 -Wall -Wextra -Iconfig -Igfx/tests/standalone_inc \
      gfx/tests/test_cpu_dispatch.cpp /tmp/rz-cpu-test/*.o \
      -o /tmp/rz-cpu-test/test_cpu_dispatch
  /tmp/rz-cpu-test/test_cpu_dispatch --bench
  rm -rf /tmp/rz-cpu-test

Cross-compile for Pentium II / Win95 (MinGW 32-bit, zero SSE):
  Replace `gcc`/`g++` with `i686-w64-mingw32-gcc`/`i686-w64-mingw32-g++`,
  add `-march=pentium2 -mno-sse -mno-sse2` (and drop `-D_M_IX86=600` since
  `__i386__` is defined natively), and add `-static-libgcc -static-libstdc++`.
  Verify 0 SSE instructions via `python3 scripts/check_no_sse.py <exe>`.
