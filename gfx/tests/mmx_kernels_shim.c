/* -*- Mode: C; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* Standalone test wrapper for modules/libimg/png/png_mmx_gcc.c.
 *
 * Includes the production PNG MMX translation unit verbatim and adds a single
 * test-only hook to enable the MMX path on x86_64 Linux hosts where the 32-bit
 * inline-asm CPUID guard in rz_png_mmx_enabled() is compiled out.
 */

#include "../../modules/libimg/png/png_mmx_gcc.c"

void
rz_test_force_png_mmx(int enabled)
{
  gRzPngHasMMX = enabled ? 1 : 0;
  gRzPngMMXPref = enabled ? 1 : 0;
}
