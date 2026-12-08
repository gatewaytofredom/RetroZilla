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
 * The Original Code is RetroZilla OS capability & resource profile tests.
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

/* Standalone unit test harness for config/rz_os_caps.h:
 *   1. Win32 version classification (Win95, Win98/ME, NT4, Win2K, XP, Vista+,
 *      Win10/11).
 *   2. 4-tier RZResourceProfile synthesis for:
 *      - 128 MB Win95 Pentium II (TINY)
 *      - 512 MB WinXP Pentium III (RETRO)
 *      - 16 GB Win11 SSE2+ 32-bit and 64-bit (MODERN)
 *      - 32 GB Linux SSE2+ 64-bit (MODERN)
 *   3. Edge cases (PII with 512 MB -> TINY, 1024 MB -> STANDARD, >2 GB without
 *      SSE2 -> STANDARD, browser.resource.profile overrides).
 *
 * Strict VC6-safe C++98.
 */

#include <stdio.h>
#include <string.h>

#include "rz_os_caps.h"

static int gFailures = 0;

#define CHECK_EQ_U(actual, expected, label) \
  do { \
    unsigned int a_ = (unsigned int)(actual); \
    unsigned int e_ = (unsigned int)(expected); \
    if (a_ != e_) { \
      printf("FAIL: %s (got %u, expected %u)\n", (label), a_, e_); \
      ++gFailures; \
    } \
  } while (0)

#define CHECK_STR(actual, expected, label) \
  do { \
    const char *a_ = (actual); \
    const char *e_ = (expected); \
    if (!a_ || strcmp(a_, e_) != 0) { \
      printf("FAIL: %s (got '%s', expected '%s')\n", \
             (label), a_ ? a_ : "(null)", e_); \
      ++gFailures; \
    } \
  } while (0)

static void
MakeSyntheticCpu(RZCpuProfile *out,
                 unsigned int vendor,
                 unsigned int family,
                 unsigned int model,
                 unsigned int isa_raw,
                 unsigned int os_mask)
{
  memset(out, 0, sizeof(*out));
  out->vendor = vendor;
  out->family = family;
  out->model = model;
  out->isa_raw = isa_raw;
  rz_cpu_apply_os_gates(out, os_mask);
  rz_cpu_classify_quirks(out);
}

static void
TestWin32VersionClassification(void)
{
  RZOsCaps caps;

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 1u, 4u, 0u, 950u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WIN95, "Win95 tier");
  CHECK_STR(caps.os_name, "win95", "Win95 name");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 1u, 4u, 10u, 2222u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WIN98_ME, "Win98 tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 1u, 4u, 90u, 3000u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WIN98_ME, "WinME tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 2u, 4u, 0u, 1381u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WINNT4, "WinNT4 tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 2u, 5u, 0u, 2195u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WIN2K, "Win2K tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 2u, 5u, 1u, 2600u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WINXP, "WinXP tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 2u, 6u, 1u, 7601u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WINVISTA, "Win7 tier");

  memset(&caps, 0, sizeof(caps));
  rz_os_classify_win32_version(&caps, 2u, 10u, 0u, 22621u);
  CHECK_EQ_U(caps.os_tier, RZ_OS_TIER_WIN10_PLUS, "Win11 tier");
  CHECK_STR(caps.os_name, "win10-plus", "Win11 name");

  printf("PASS: Win32 version classification\n");
}

static void
TestSyntheticResourceProfiles(void)
{
  RZCpuProfile cpu;
  RZResourceProfile prof;
  RZOsCaps os;

  /* 1. 128 MB Win95 Pentium II -> TINY */
  memset(&os, 0, sizeof(os));
  rz_os_classify_win32_version(&os, 1u, 4u, 0u, 950u);
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 5u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX, 0u);
  rz_os_compute_resource_profile(128u, &cpu, 16u, os.os_tier, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_TINY, "128MB Win95 PII tier");
  CHECK_STR(prof.tier_name, "tiny", "128MB Win95 PII tier_name");
  CHECK_EQ_U(prof.js_gc_cap_mb, 32u, "TINY js_gc_cap_mb");
  CHECK_EQ_U(prof.frame_arena_chunk_bytes, 4096u, "TINY frame_arena_chunk_bytes");
  CHECK_EQ_U(prof.mem_cache_mb, 4u, "TINY mem_cache_mb");
  CHECK_EQ_U(prof.bfcache_max_viewers, 0u, "TINY bfcache_max_viewers");
  CHECK_EQ_U(prof.ws_trim_idle_sec, 10u, "TINY ws_trim_idle_sec");
  CHECK_EQ_U(prof.fast_jpeg_dct, 1u, "TINY fast_jpeg_dct");
  CHECK_EQ_U(prof.max_http_conns_per_host, 4u, "TINY max_http_conns_per_host");

  /* 2. 512 MB WinXP Pentium III -> RETRO */
  memset(&os, 0, sizeof(os));
  rz_os_classify_win32_version(&os, 2u, 5u, 1u, 2600u);
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 8u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE,
                   RZ_CPU_ISA_SSE);
  rz_os_compute_resource_profile(512u, &cpu, 32u, os.os_tier, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_RETRO, "512MB WinXP PIII tier");
  CHECK_STR(prof.tier_name, "retro", "512MB WinXP PIII tier_name");
  CHECK_EQ_U(prof.js_gc_cap_mb, 96u, "RETRO js_gc_cap_mb");
  CHECK_EQ_U(prof.frame_arena_chunk_bytes, 8192u, "RETRO frame_arena_chunk_bytes");
  CHECK_EQ_U(prof.mem_cache_mb, 16u, "RETRO mem_cache_mb");
  CHECK_EQ_U(prof.bfcache_max_viewers, 2u, "RETRO bfcache_max_viewers");
  CHECK_EQ_U(prof.ws_trim_idle_sec, 30u, "RETRO ws_trim_idle_sec");
  CHECK_EQ_U(prof.fast_jpeg_dct, 0u, "RETRO fast_jpeg_dct");
  CHECK_EQ_U(prof.max_http_conns_per_host, 6u, "RETRO max_http_conns_per_host");

  /* 3a. 16 GB Win11 SSE2+ (32-bit build) -> MODERN (1536 MB GC cap) */
  memset(&os, 0, sizeof(os));
  rz_os_classify_win32_version(&os, 2u, 10u, 0u, 22621u);
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 154u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                   RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_AVX2,
                   RZ_CPU_ISA_XMM_MASK | RZ_CPU_ISA_YMM_MASK);
  rz_os_compute_resource_profile(16384u, &cpu, 32u, os.os_tier, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_MODERN, "16GB Win11 32-bit tier");
  CHECK_STR(prof.tier_name, "modern", "16GB Win11 32-bit tier_name");
  CHECK_EQ_U(prof.js_gc_cap_mb, 1536u, "MODERN 32-bit js_gc_cap_mb");
  CHECK_EQ_U(prof.frame_arena_chunk_bytes, 32768u, "MODERN frame_arena_chunk_bytes");
  CHECK_EQ_U(prof.mem_cache_mb, 192u, "MODERN mem_cache_mb");
  CHECK_EQ_U(prof.bfcache_max_viewers, 8u, "MODERN bfcache_max_viewers");
  CHECK_EQ_U(prof.ws_trim_idle_sec, 0u, "MODERN ws_trim_idle_sec");
  CHECK_EQ_U(prof.fast_jpeg_dct, 0u, "MODERN fast_jpeg_dct");

  /* 3b. 16 GB Win11 SSE2+ (64-bit build) -> MODERN (4096 MB GC cap) */
  rz_os_compute_resource_profile(16384u, &cpu, 32u, os.os_tier, 1u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_MODERN, "16GB Win11 64-bit tier");
  CHECK_EQ_U(prof.js_gc_cap_mb, 4096u, "MODERN 64-bit js_gc_cap_mb");

  /* 4. 32 GB Linux SSE2+ (64-bit) -> MODERN */
  rz_os_compute_resource_profile(32768u, &cpu, 24u, RZ_OS_TIER_LINUX, 1u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_MODERN, "32GB Linux 64-bit tier");
  CHECK_EQ_U(prof.js_gc_cap_mb, 4096u, "32GB Linux js_gc_cap_mb");
  CHECK_EQ_U(prof.frame_arena_chunk_bytes, 32768u, "32GB Linux arena");
  CHECK_EQ_U(prof.mem_cache_mb, 192u, "32GB Linux mem_cache_mb");
  CHECK_EQ_U(prof.bfcache_max_viewers, 8u, "32GB Linux bfcache");

  printf("PASS: synthetic 4-tier resource profiles\n");
}

static void
TestEdgeCasesAndOverrides(void)
{
  RZCpuProfile cpu;
  RZResourceProfile prof;

  /* PII with 512 MB RAM still maps to TINY due to P5/PII CPU floor */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 5u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX, 0u);
  rz_os_compute_resource_profile(512u, &cpu, 32u, RZ_OS_TIER_WIN2K, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_TINY, "512MB PII -> TINY");

  /* 1024 MB WinXP P4 -> STANDARD */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 15u, 2u,
                   RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE | RZ_CPU_ISA_SSE2,
                   RZ_CPU_ISA_XMM_MASK);
  rz_os_compute_resource_profile(1024u, &cpu, 32u, RZ_OS_TIER_WINXP, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_STANDARD, "1024MB WinXP P4 -> STANDARD");
  CHECK_EQ_U(prof.js_gc_cap_mb, 384u, "STANDARD js_gc_cap_mb");
  CHECK_EQ_U(prof.frame_arena_chunk_bytes, 16384u, "STANDARD arena");
  CHECK_EQ_U(prof.mem_cache_mb, 64u, "STANDARD mem_cache_mb");
  CHECK_EQ_U(prof.bfcache_max_viewers, 5u, "STANDARD bfcache");
  CHECK_EQ_U(prof.ws_trim_idle_sec, 0u, "STANDARD ws_trim_idle_sec");

  /* 4 GB RAM without usable SSE2 -> STANDARD (not MODERN) */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 8u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE,
                   RZ_CPU_ISA_SSE);
  rz_os_compute_resource_profile(4096u, &cpu, 32u, RZ_OS_TIER_WINXP, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_STANDARD, "4GB without SSE2 -> STANDARD");

  /* Pref override parsing */
  CHECK_EQ_U(rz_os_parse_resource_tier("auto"), RZ_RES_TIER_AUTO, "parse auto");
  CHECK_EQ_U(rz_os_parse_resource_tier("tiny"), RZ_RES_TIER_TINY, "parse tiny");
  CHECK_EQ_U(rz_os_parse_resource_tier("retro"), RZ_RES_TIER_RETRO, "parse retro");
  CHECK_EQ_U(rz_os_parse_resource_tier("standard"), RZ_RES_TIER_STANDARD, "parse standard");
  CHECK_EQ_U(rz_os_parse_resource_tier("modern"), RZ_RES_TIER_MODERN, "parse modern");
  CHECK_EQ_U(rz_os_parse_resource_tier("bogus"), RZ_RES_TIER_AUTO, "parse unknown");

  /* Explicit override wins over hardware */
  rz_os_compute_resource_profile(16384u, &cpu, 32u, RZ_OS_TIER_LINUX, 1u,
                                 RZ_RES_TIER_TINY, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_TINY, "override to TINY");

  printf("PASS: edge cases and pref overrides\n");
}

static void
TestInOrderAndCentaurProfiles(void)
{
  RZCpuProfile cpu;
  RZResourceProfile prof;

  /* Atom N270 (Bonnell, family 6 model 28), 2 GB RAM -> STANDARD (not TINY) */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 6u, 28u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                   RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_SSE3 | RZ_CPU_ISA_SSSE3,
                   RZ_CPU_ISA_XMM_MASK);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 1u,
             "Atom N270 keeps IN_ORDER quirk");
  CHECK_EQ_U(rz_os_cpu_is_p5_or_pii(&cpu), 0u,
             "Atom N270 is not P5/PII");
  rz_os_compute_resource_profile(2048u, &cpu, 32u, RZ_OS_TIER_WINXP, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_STANDARD,
             "Atom N270 2GB -> STANDARD");
  CHECK_STR(prof.tier_name, "standard",
            "Atom N270 2GB tier_name");

  /* VIA Nano (Isaiah, Centaur family 6 model 15), 8 GB RAM -> MODERN */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_CENTAUR, 6u, 15u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                   RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_SSE3 | RZ_CPU_ISA_SSSE3,
                   RZ_CPU_ISA_XMM_MASK);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 0u,
             "VIA Nano does not set IN_ORDER quirk");
  CHECK_EQ_U(rz_os_cpu_is_p5_or_pii(&cpu), 0u,
             "VIA Nano is not P5/PII");
  rz_os_compute_resource_profile(8192u, &cpu, 24u, RZ_OS_TIER_LINUX, 1u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_MODERN,
             "VIA Nano 8GB -> MODERN");
  CHECK_STR(prof.tier_name, "modern",
            "VIA Nano 8GB tier_name");

  /* Zhaoxin (Centaur family 7), 8 GB RAM -> MODERN (not in-order) */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_CENTAUR, 7u, 27u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                   RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_SSE3 | RZ_CPU_ISA_SSSE3 |
                   RZ_CPU_ISA_SSE4_1 | RZ_CPU_ISA_AVX,
                   RZ_CPU_ISA_XMM_MASK | RZ_CPU_ISA_YMM_MASK);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 0u,
             "Zhaoxin does not set IN_ORDER quirk");
  CHECK_EQ_U(rz_os_cpu_is_p5_or_pii(&cpu), 0u,
             "Zhaoxin is not P5/PII");
  rz_os_compute_resource_profile(8192u, &cpu, 24u, RZ_OS_TIER_LINUX, 1u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_MODERN,
             "Zhaoxin 8GB -> MODERN");

  /* VIA C3 Samuel 2 (Centaur family 6 model 7, no SSE), 256 MB RAM -> TINY */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_CENTAUR, 6u, 7u,
                   RZ_CPU_ISA_MMX, 0u);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 1u,
             "VIA C3 keeps IN_ORDER quirk");
  CHECK_EQ_U(rz_os_cpu_is_p5_or_pii(&cpu), 1u,
             "VIA C3 (no SSE) is P5/PII class");
  rz_os_compute_resource_profile(256u, &cpu, 16u, RZ_OS_TIER_WIN98_ME, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_TINY,
             "VIA C3 256MB -> TINY");
  CHECK_STR(prof.tier_name, "tiny",
            "VIA C3 256MB tier_name");

  /* VIA C7 (Centaur family 6 model 10, SSE2), keeps IN_ORDER, 512 MB -> RETRO */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_CENTAUR, 6u, 10u,
                   RZ_CPU_ISA_CMOV | RZ_CPU_ISA_MMX | RZ_CPU_ISA_SSE |
                   RZ_CPU_ISA_SSE2,
                   RZ_CPU_ISA_XMM_MASK);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 1u,
             "VIA C7 keeps IN_ORDER quirk");
  rz_os_compute_resource_profile(512u, &cpu, 32u, RZ_OS_TIER_WINXP, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_RETRO,
             "VIA C7 512MB -> RETRO");

  /* Intel Pentium MMX (P55C, family 5 model 4), 128 MB RAM -> TINY */
  MakeSyntheticCpu(&cpu, RZ_CPU_VENDOR_INTEL, 5u, 4u,
                   RZ_CPU_ISA_MMX, 0u);
  CHECK_EQ_U((cpu.quirks & RZ_CPU_QUIRK_IN_ORDER) != 0u, 1u,
             "Pentium MMX keeps IN_ORDER quirk");
  CHECK_EQ_U(rz_os_cpu_is_p5_or_pii(&cpu), 1u,
             "Pentium MMX is P5/PII class");
  rz_os_compute_resource_profile(128u, &cpu, 16u, RZ_OS_TIER_WIN95, 0u,
                                 RZ_RES_TIER_AUTO, &prof);
  CHECK_EQ_U(prof.tier, RZ_RES_TIER_TINY,
             "Pentium MMX 128MB -> TINY");
  CHECK_STR(prof.tier_name, "tiny",
            "Pentium MMX 128MB tier_name");

  printf("PASS: in-order and Centaur CPU resource profiles\n");
}

int
main(void)
{
  TestWin32VersionClassification();
  TestSyntheticResourceProfiles();
  TestEdgeCasesAndOverrides();
  TestInOrderAndCentaurProfiles();

  if (gFailures != 0) {
    printf("FAILED: %d check(s) failed\n", gFailures);
    return 1;
  }
  printf("ALL PASS\n");
  return 0;
}
