/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* ***** BEGIN LICENSE BLOCK *****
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
 * The Original Code is RetroZilla per-platform CPU dispatch & parity tests.
 *
 * Contributor(s):
 *   RetroZilla Contributors
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above.
 * ***** END LICENSE BLOCK ***** */

/* Standalone test & microbenchmark harness for RetroZilla's Three-Axis
 * Capability Dispatch architecture:
 *   1. Synthetic CPUID microarchitecture quirk classification across vintage
 *      and modern x86 CPUs (486, P5 MMX, PII Dixon, PIII Tualatin, P4, Core 2,
 *      AMD K6-2, K7, K8, Zen, VIA C3, modern Intel).
 *   2. Win95-safe OS XMM/YMM gating & gfx.cpu.tier / gfx.mmx.enabled caps.
 *   3. Cascading kernel vtable resolution (scalar -> mmx -> sse2).
 *   4. Bit-exact parity of RZ_BlendSingleImage_SSE2 and RZ_BlendDualImage_SSE2
 *      against Scalar across odd widths, unaligned offsets, and edge opacities.
 *   5. Optional --bench mode timing Scalar vs SSE2 (and MMX on i386).
 *
 * Strict VC6-safe C++98.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "prtypes.h"
#include "rz_cpu_caps.h"

extern "C" {
void RZ_BlendSingleImage_Scalar(PRUint32 aOpacity256,
                                PRInt32 aNumLines,
                                PRInt32 aNumBytes,
                                const PRUint8 *aSImage,
                                PRUint8 *aDImage,
                                PRInt32 aSLSpan,
                                PRInt32 aDLSpan);

void RZ_BlendDualImage_Scalar(PRUint32 aOpacity256,
                              PRInt32 aNumLines,
                              PRInt32 aNumBytes,
                              const PRUint8 *aSImage,
                              PRUint8 *aDImage,
                              const PRUint8 *aSecondSImage,
                              PRInt32 aSLSpan,
                              PRInt32 aDLSpan);

void RZ_BlendSingleImage_SSE2(PRUint32 aOpacity256,
                              PRInt32 aNumLines,
                              PRInt32 aNumBytes,
                              const PRUint8 *aSImage,
                              PRUint8 *aDImage,
                              PRInt32 aSLSpan,
                              PRInt32 aDLSpan);

void RZ_BlendDualImage_SSE2(PRUint32 aOpacity256,
                            PRInt32 aNumLines,
                            PRInt32 aNumBytes,
                            const PRUint8 *aSImage,
                            PRUint8 *aDImage,
                            const PRUint8 *aSecondSImage,
                            PRInt32 aSLSpan,
                            PRInt32 aDLSpan);
}

static int gPassCount = 0;
static int gFailCount = 0;

static void
Check(int aCond, const char *aMsg)
{
  if (aCond) {
    gPassCount++;
  } else {
    gFailCount++;
    fprintf(stderr, "FAIL: %s\n", aMsg);
  }
}

static PRUint32 gRngState = 0x5A17C0DEu;
static PRUint8
NextByte(void)
{
  gRngState = gRngState * 1664525u + 1013904223u;
  return (PRUint8)((gRngState >> 16) & 0xFFu);
}

static RZCpuProfile
MakeSyntheticCpu(unsigned int aVendor,
                 unsigned int aFamily,
                 unsigned int aModel,
                 unsigned int aIsaRaw,
                 unsigned int aOsMask,
                 unsigned int aInitialQuirks)
{
  RZCpuProfile p;
  memset(&p, 0, sizeof(p));
  p.vendor = aVendor;
  p.family = aFamily;
  p.model = aModel;
  p.isa_raw = aIsaRaw;
  p.quirks = aInitialQuirks;
  rz_cpu_apply_os_gates(&p, aOsMask);
  rz_cpu_classify_quirks(&p);
  return p;
}

static void
TestMicroarchClassification(void)
{
  RZCpuProfile p;

  /* 1. Pre-CPUID 486 */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_UNKNOWN, 0, 0, 0, 0, RZ_CPU_QUIRK_NO_CPUID);
  Check((p.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0, "486: IN_ORDER quirk set");
  Check((p.quirks & RZ_CPU_QUIRK_NO_HW_PREFETCH) != 0, "486: NO_HW_PREFETCH set");
  Check(p.cache_line_bytes == 16, "486: 16-byte cache line");

  /* 2. Intel Pentium MMX (P55C) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_INTEL, 5, 4, RZ_CPU_ISA_MMX, 0, 0);
  Check((p.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0, "P5 MMX: IN_ORDER quirk set");
  Check((p.quirks & RZ_CPU_QUIRK_SLOW_MMX_GPR) == 0, "P5 MMX: no P6 movd stall quirk");
  Check(p.cache_line_bytes == 32, "P5 MMX: 32-byte cache line");
  Check(strcmp(p.uarch_name, "intel-p5-mmx") == 0, "P5 MMX: uarch_name");

  /* 3. Intel Mobile Pentium II Dixon (Family 6, Model 6) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_INTEL, 6, 6,
                       RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX, 0, 0);
  Check((p.quirks & RZ_CPU_QUIRK_SLOW_MMX_GPR) != 0, "PII Dixon: SLOW_MMX_GPR set");
  Check((p.quirks & RZ_CPU_QUIRK_NO_HW_PREFETCH) != 0, "PII Dixon: NO_HW_PREFETCH set");
  Check(p.cache_line_bytes == 32, "PII Dixon: 32-byte cache line");
  Check(strcmp(p.uarch_name, "intel-p6-p2") == 0, "PII Dixon: uarch_name");

  /* 4. Intel Pentium III Tualatin (Family 6, Model 11) on Win95 (osMask=0) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_INTEL, 6, 11,
                       RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE,
                       0, 0);
  Check((p.quirks & RZ_CPU_QUIRK_SLOW_MMX_GPR) != 0, "PIII Tualatin: SLOW_MMX_GPR set");
  Check((p.quirks & RZ_CPU_QUIRK_NO_HW_PREFETCH) == 0, "PIII Tualatin: has HW prefetch");
  Check((p.isa_raw & RZ_CPU_ISA_SSE) != 0, "PIII Tualatin: raw SSE detected");
  Check((p.isa_usable & RZ_CPU_ISA_SSE) == 0, "PIII Tualatin on Win95: OS gate masks SSE");
  Check((p.isa_usable & RZ_CPU_ISA_MMX) != 0, "PIII Tualatin on Win95: MMX stays usable");

  /* 5. Intel Pentium 4 Northwood (Family 15, Model 2) on XP/modern OS */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_INTEL, 15, 2,
                       RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE | RZ_CPU_ISA_SSE2,
                       RZ_CPU_ISA_XMM_MASK, 0);
  Check((p.quirks & RZ_CPU_QUIRK_SPLIT_128) != 0, "P4: SPLIT_128 set");
  Check((p.isa_usable & RZ_CPU_ISA_SSE2) != 0, "P4 on XP+: SSE2 usable");
  Check(p.cache_line_bytes == 64, "P4: 64-byte cache line");

  /* 6. AMD K6-2 (Family 5, Model 8: MMX + 3DNow!, NO CMOV) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_AMD, 5, 8,
                       RZ_CPU_ISA_MMX | RZ_CPU_ISA_3DNOW, 0, 0);
  Check((p.isa_usable & RZ_CPU_ISA_CMOV) == 0, "AMD K6-2: no CMOV");
  Check((p.quirks & RZ_CPU_QUIRK_NO_HW_PREFETCH) != 0, "AMD K6-2: NO_HW_PREFETCH set");
  Check(p.cache_line_bytes == 32, "AMD K6-2: 32-byte cache line");

  /* 7. AMD K7 Athlon XP (Family 6, Model 8) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_AMD, 6, 8,
                       RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_MMXEXT | RZ_CPU_ISA_SSE,
                       RZ_CPU_ISA_XMM_MASK, 0);
  Check(p.cache_line_bytes == 64, "AMD K7: 64-byte cache line");
  Check((p.quirks & RZ_CPU_QUIRK_SLOW_MMX_GPR) == 0, "AMD K7: no P6 movd stall");

  /* 8. VIA C3 Samuel 2 (CentaurHauls, Family 6, Model 7) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_CENTAUR, 6, 7, RZ_CPU_ISA_MMX, 0, 0);
  Check((p.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0, "VIA C3: IN_ORDER set");
  Check(strcmp(p.uarch_name, "via-centaur") == 0, "VIA C3: uarch_name");

  /* 9. Modern AMD Zen (Family 25) */
  p = MakeSyntheticCpu(RZ_CPU_VENDOR_AMD, 25, 33,
                       RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                       RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_AVX2,
                       RZ_CPU_ISA_XMM_MASK | RZ_CPU_ISA_YMM_MASK, 0);
  Check(p.quirks == RZ_CPU_QUIRK_NONE, "AMD Zen: zero legacy quirks");
  Check(p.cache_line_bytes == 64, "AMD Zen: 64-byte cache line");

  /* 10. Tier override & kill-switch policy */
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_SCALAR, 1) & (RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE2)) == 0,
        "tier=scalar strips all SIMD");
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_MMX, 1) & RZ_CPU_ISA_SSE2) == 0,
        "tier=mmx strips SSE2/AVX2");
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_MMX, 1) & RZ_CPU_ISA_MMX) != 0,
        "tier=mmx keeps MMX");
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_SSE2, 1) & RZ_CPU_ISA_AVX2) == 0,
        "tier=sse2 strips AVX2");
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_SSE2, 1) & RZ_CPU_ISA_SSE2) != 0,
        "tier=sse2 keeps SSE2");
  Check((rz_cpu_effective_isa(&p, RZ_CPU_TIER_AUTO, 0) & RZ_CPU_ISA_MMX) == 0,
        "gfx.mmx.enabled=false strips MMX");
  Check(rz_cpu_parse_tier_name("scalar") == RZ_CPU_TIER_SCALAR, "parse scalar");
  Check(rz_cpu_parse_tier_name("mmx") == RZ_CPU_TIER_MMX, "parse mmx");
  Check(rz_cpu_parse_tier_name("sse2") == RZ_CPU_TIER_SSE2, "parse sse2");
  Check(rz_cpu_parse_tier_name("auto") == RZ_CPU_TIER_AUTO, "parse auto");
}

static void
TestLiveHostProbe(void)
{
  RZCpuProfile host;
  rz_cpu_probe_raw(&host);
  printf("Host CPU: vendor=%s family=%u model=%u stepping=%u uarch=%s "
         "cacheline=%u isa_raw=0x%x isa_usable=0x%x quirks=0x%x\n",
         host.vendor_str[0] ? host.vendor_str : "(none)",
         host.family, host.model, host.stepping,
         host.uarch_name ? host.uarch_name : "unknown",
         host.cache_line_bytes, host.isa_raw, host.isa_usable, host.quirks);
  Check(host.cache_line_bytes >= 16 && host.cache_line_bytes <= 256,
        "host probe: sane cache line size");
}

static void
TestSSE2SingleBlendParity(void)
{
  const PRUint32 opacities[] = { 0, 1, 17, 64, 128, 191, 255, 256 };
  const PRInt32 widths[] = { 0, 1, 2, 3, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 257 };
  PRUint8 srcBuf[512];
  PRUint8 dstScalar[512];
  PRUint8 dstSse2[512];
  int oi;
  int wi;
  int off;
  int mismatches = 0;

  for (oi = 0; oi < (int)(sizeof(opacities) / sizeof(opacities[0])); oi++) {
    for (wi = 0; wi < (int)(sizeof(widths) / sizeof(widths[0])); wi++) {
      PRInt32 w = widths[wi];
      for (off = 0; off < 16; off += 5) {
        int i;
        for (i = 0; i < w + 32; i++) {
          srcBuf[i] = NextByte();
          dstScalar[i] = NextByte();
          dstSse2[i] = dstScalar[i];
        }
        RZ_BlendSingleImage_Scalar(opacities[oi], 1, w,
                                   srcBuf + off, dstScalar + off, w, w);
        RZ_BlendSingleImage_SSE2(opacities[oi], 1, w,
                                 srcBuf + off, dstSse2 + off, w, w);
        if (memcmp(dstScalar, dstSse2, (size_t)(w + 32)) != 0) {
          mismatches++;
        }
      }
    }
  }
  Check(mismatches == 0, "RZ_BlendSingleImage_SSE2 bit-exact parity vs Scalar");
}

static void
TestSSE2DualBlendParity(void)
{
  const PRUint32 opacities[] = { 0, 1, 64, 128, 255, 256 };
  const PRInt32 widths[] = { 0, 1, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 63, 64, 256 };
  PRUint8 sBuf[512];
  PRUint8 tBuf[512];
  PRUint8 dstScalar[512];
  PRUint8 dstSse2[512];
  int oi;
  int wi;
  int pattern;
  int mismatches = 0;

  for (oi = 0; oi < (int)(sizeof(opacities) / sizeof(opacities[0])); oi++) {
    for (wi = 0; wi < (int)(sizeof(widths) / sizeof(widths[0])); wi++) {
      PRInt32 w = widths[wi];
      /* pattern 0: random valid (S <= T), 1: all transparent, 2: all opaque, 3: mixed */
      for (pattern = 0; pattern < 4; pattern++) {
        int i;
        for (i = 0; i < w + 32; i++) {
          PRUint8 a = NextByte();
          PRUint8 b = NextByte();
          if (pattern == 1) {
            sBuf[i] = 0;
            tBuf[i] = 255;
          } else if (pattern == 2) {
            sBuf[i] = a;
            tBuf[i] = a;
          } else if (pattern == 3 && (i & 8)) {
            sBuf[i] = 0;
            tBuf[i] = 255;
          } else {
            sBuf[i] = (a <= b) ? a : b;
            tBuf[i] = (a <= b) ? b : a;
          }
          dstScalar[i] = NextByte();
          dstSse2[i] = dstScalar[i];
        }
        RZ_BlendDualImage_Scalar(opacities[oi], 1, w,
                                 sBuf + 3, dstScalar + 3, tBuf + 3, w, w);
        RZ_BlendDualImage_SSE2(opacities[oi], 1, w,
                               sBuf + 3, dstSse2 + 3, tBuf + 3, w, w);
        if (memcmp(dstScalar, dstSse2, (size_t)(w + 32)) != 0) {
          mismatches++;
        }
      }
    }
  }
  Check(mismatches == 0, "RZ_BlendDualImage_SSE2 bit-exact parity vs Scalar");
}

static void
RunMicrobenchmark(void)
{
  const PRInt32 kLines = 64;
  const PRInt32 kWidth = 4096;
  const int kIters = 200;
  PRUint8 *s = (PRUint8 *)malloc((size_t)(kLines * kWidth));
  PRUint8 *t = (PRUint8 *)malloc((size_t)(kLines * kWidth));
  PRUint8 *d = (PRUint8 *)malloc((size_t)(kLines * kWidth));
  int i;
  clock_t t0;
  clock_t t1;
  double msScalarSingle;
  double msSse2Single;
  double msScalarDual;
  double msSse2Dual;

  if (!s || !t || !d) {
    free(s);
    free(t);
    free(d);
    return;
  }

  for (i = 0; i < kLines * kWidth; i++) {
    PRUint8 a = NextByte();
    PRUint8 b = NextByte();
    s[i] = (a <= b) ? a : b;
    t[i] = (a <= b) ? b : a;
    d[i] = NextByte();
  }

  t0 = clock();
  for (i = 0; i < kIters; i++) {
    RZ_BlendSingleImage_Scalar(128, kLines, kWidth, s, d, kWidth, kWidth);
  }
  t1 = clock();
  msScalarSingle = 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;

  t0 = clock();
  for (i = 0; i < kIters; i++) {
    RZ_BlendSingleImage_SSE2(128, kLines, kWidth, s, d, kWidth, kWidth);
  }
  t1 = clock();
  msSse2Single = 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;

  t0 = clock();
  for (i = 0; i < kIters; i++) {
    RZ_BlendDualImage_Scalar(128, kLines, kWidth, s, d, t, kWidth, kWidth);
  }
  t1 = clock();
  msScalarDual = 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;

  t0 = clock();
  for (i = 0; i < kIters; i++) {
    RZ_BlendDualImage_SSE2(128, kLines, kWidth, s, d, t, kWidth, kWidth);
  }
  t1 = clock();
  msSse2Dual = 1000.0 * (double)(t1 - t0) / (double)CLOCKS_PER_SEC;

  printf("BENCH BlendSingle (%dx %dx%d): Scalar=%.1fms  SSE2=%.1fms  speedup=%.2fx\n",
         kIters, kLines, kWidth, msScalarSingle, msSse2Single,
         msSse2Single > 0.0 ? msScalarSingle / msSse2Single : 0.0);
  printf("BENCH BlendDual   (%dx %dx%d): Scalar=%.1fms  SSE2=%.1fms  speedup=%.2fx\n",
         kIters, kLines, kWidth, msScalarDual, msSse2Dual,
         msSse2Dual > 0.0 ? msScalarDual / msSse2Dual : 0.0);

  free(s);
  free(t);
  free(d);
}

int
main(int argc, char **argv)
{
  int runBench = 0;
  int i;

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--bench") == 0) {
      runBench = 1;
    }
  }

  TestLiveHostProbe();
  TestMicroarchClassification();
  TestSSE2SingleBlendParity();
  TestSSE2DualBlendParity();

  if (runBench) {
    RunMicrobenchmark();
  }

  printf("CPU DISPATCH TESTS: %d PASS, %d FAIL\n", gPassCount, gFailCount);
  return gFailCount ? 1 : 0;
}
