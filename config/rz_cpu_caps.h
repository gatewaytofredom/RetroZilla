/* -*- Mode: C; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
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
 * The Original Code is RetroZilla per-platform CPU capability detection.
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

#ifndef rz_cpu_caps_h___
#define rz_cpu_caps_h___

/* Zero-dependency strict C89 CPU ISA + microarchitecture quirk probe.
 *
 * Shared across all build tiers (jpeg, libpng, gfx, tests) so CPUID,
 * extended family/model decoding, cache-line geometry, and microarch
 * quirk classification live in one place.
 *
 * Two orthogonal bitmasks:
 *   1. RZ_CPU_ISA_*   : legal instructions on CPU (and OS for XMM/YMM)
 *   2. RZ_CPU_QUIRK_* : microarchitecture behavioral traits (what is fast)
 */

#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__)
#define RZ_CPU_STATIC_FN static __inline__ __attribute__((unused))
#elif defined(_MSC_VER)
#define RZ_CPU_STATIC_FN static __inline
#else
#define RZ_CPU_STATIC_FN static
#endif

/* ---- Axis 1: ISA Capability Bits ---- */
#define RZ_CPU_ISA_NONE    0u
#define RZ_CPU_ISA_CMOV    (1u << 0)
#define RZ_CPU_ISA_MMX     (1u << 1)
#define RZ_CPU_ISA_MMXEXT  (1u << 2)  /* AMD MMX ext / SSE integer subset */
#define RZ_CPU_ISA_3DNOW   (1u << 3)
#define RZ_CPU_ISA_SSE     (1u << 4)  /* Requires OS XMM context save */
#define RZ_CPU_ISA_SSE2    (1u << 5)  /* Requires OS XMM context save */
#define RZ_CPU_ISA_SSE3    (1u << 6)  /* Requires OS XMM context save */
#define RZ_CPU_ISA_SSSE3   (1u << 7)  /* Requires OS XMM context save */
#define RZ_CPU_ISA_SSE4_1  (1u << 8)  /* Requires OS XMM context save */
#define RZ_CPU_ISA_AVX     (1u << 9)  /* Requires OSXSAVE + XCR0 YMM */
#define RZ_CPU_ISA_AVX2    (1u << 10) /* Requires OSXSAVE + XCR0 YMM */
#define RZ_CPU_ISA_NEON    (1u << 11) /* ARM / AArch64 NEON */

#define RZ_CPU_ISA_XMM_MASK \
  (RZ_CPU_ISA_SSE | RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_SSE3 | \
   RZ_CPU_ISA_SSSE3 | RZ_CPU_ISA_SSE4_1)
#define RZ_CPU_ISA_YMM_MASK \
  (RZ_CPU_ISA_AVX | RZ_CPU_ISA_AVX2)

/* ---- Axis 2: Microarchitecture Quirk Bits ---- */
#define RZ_CPU_QUIRK_NONE           0u
#define RZ_CPU_QUIRK_SLOW_MMX_GPR   (1u << 0) /* P6/PII/PIII: movd stall */
#define RZ_CPU_QUIRK_IN_ORDER       (1u << 1) /* 486/P5/C3/early Atom */
#define RZ_CPU_QUIRK_SLOW_UNALIGNED (1u << 2) /* Pre-Nehalem / K6 / P5 / P6 */
#define RZ_CPU_QUIRK_NO_HW_PREFETCH (1u << 3) /* 486/P5/PII/Katmai/K6 */
#define RZ_CPU_QUIRK_SPLIT_128      (1u << 4) /* P4/K8/Core1 split 128-bit */
#define RZ_CPU_QUIRK_NO_CPUID       (1u << 5) /* 386 / early 486 */

/* ---- CPU Vendor Identifiers ---- */
#define RZ_CPU_VENDOR_UNKNOWN   0
#define RZ_CPU_VENDOR_INTEL     1
#define RZ_CPU_VENDOR_AMD       2
#define RZ_CPU_VENDOR_CYRIX     3
#define RZ_CPU_VENDOR_CENTAUR   4
#define RZ_CPU_VENDOR_TRANSMETA 5
#define RZ_CPU_VENDOR_ARM       6
#define RZ_CPU_VENDOR_OTHER     7

/* ---- User / Pref Tier Override ---- */
#define RZ_CPU_TIER_AUTO   0
#define RZ_CPU_TIER_SCALAR 1
#define RZ_CPU_TIER_MMX    2
#define RZ_CPU_TIER_SSE2   3
#define RZ_CPU_TIER_AVX2   4

typedef struct RZCpuProfile {
  unsigned int vendor;
  char         vendor_str[13];
  unsigned int family;
  unsigned int model;
  unsigned int stepping;
  unsigned int isa_raw;         /* Raw CPUID hardware bits */
  unsigned int isa_usable;      /* Legal on both CPU and host OS */
  unsigned int quirks;          /* RZ_CPU_QUIRK_* behavioral flags */
  unsigned int cache_line_bytes;/* L1 cache line size (32 or 64) */
  const char  *uarch_name;      /* Diagnostic microarchitecture label */
} RZCpuProfile;

/* Classify vendor/family/model into microarchitecture quirk flags and
 * cache-line defaults. Pure data function: testable with synthetic
 * RZCpuProfile structs without requiring physical vintage hardware. */
RZ_CPU_STATIC_FN void
rz_cpu_classify_quirks(RZCpuProfile *p)
{
  unsigned int q;
  unsigned int fam;
  unsigned int mod;

  if (!p) {
    return;
  }

  q = p->quirks & RZ_CPU_QUIRK_NO_CPUID;
  fam = p->family;
  mod = p->model;

  if (p->cache_line_bytes == 0) {
    p->cache_line_bytes = 32;
  }
  if (!p->uarch_name) {
    p->uarch_name = "generic";
  }

  if (q & RZ_CPU_QUIRK_NO_CPUID) {
    q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED |
         RZ_CPU_QUIRK_NO_HW_PREFETCH;
    p->cache_line_bytes = 16;
    p->uarch_name = "x86-pre-cpuid";
    p->quirks = q;
    return;
  }

  if (p->vendor == RZ_CPU_VENDOR_INTEL) {
    if (fam == 4) {
      q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED |
           RZ_CPU_QUIRK_NO_HW_PREFETCH;
      p->cache_line_bytes = 16;
      p->uarch_name = "intel-486";
    } else if (fam == 5) {
      /* P5 / Pentium MMX (P55C): in-order dual-issue, 32B cache line */
      q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED |
           RZ_CPU_QUIRK_NO_HW_PREFETCH;
      p->cache_line_bytes = 32;
      p->uarch_name = (p->isa_raw & RZ_CPU_ISA_MMX) ? "intel-p5-mmx" : "intel-p5";
    } else if (fam == 6) {
      if (mod <= 6) {
        /* Pentium Pro (1), Pentium II Klamath (3), Deschutes (5), Dixon (6) */
        q |= RZ_CPU_QUIRK_SLOW_MMX_GPR | RZ_CPU_QUIRK_SLOW_UNALIGNED |
             RZ_CPU_QUIRK_NO_HW_PREFETCH;
        p->cache_line_bytes = 32;
        p->uarch_name = (mod == 1) ? "intel-ppro" : "intel-p6-p2";
      } else if (mod == 7 || mod == 8 || mod == 10) {
        /* Pentium III Katmai (7), Coppermine (8), Cascades (10) */
        q |= RZ_CPU_QUIRK_SLOW_MMX_GPR | RZ_CPU_QUIRK_SLOW_UNALIGNED |
             RZ_CPU_QUIRK_NO_HW_PREFETCH;
        p->cache_line_bytes = 32;
        p->uarch_name = "intel-p6-p3";
      } else if (mod == 11) {
        /* Pentium III Tualatin: added L2 hardware data prefetcher */
        q |= RZ_CPU_QUIRK_SLOW_MMX_GPR | RZ_CPU_QUIRK_SLOW_UNALIGNED;
        p->cache_line_bytes = 32;
        p->uarch_name = "intel-p6-tualatin";
      } else if (mod == 9 || mod == 13 || mod == 14) {
        /* Pentium M Banias/Dothan (9, 13), Core 1 Yonah (14) */
        q |= RZ_CPU_QUIRK_SLOW_MMX_GPR | RZ_CPU_QUIRK_SLOW_UNALIGNED |
             RZ_CPU_QUIRK_SPLIT_128;
        p->cache_line_bytes = 64;
        p->uarch_name = (mod == 14) ? "intel-core-yonah" : "intel-pentium-m";
      } else if (mod == 15 || mod == 22 || mod == 23 || mod == 29) {
        /* Core 2 Merom/Conroe/Penryn: full 128-bit SSE, still slow unaligned */
        q |= RZ_CPU_QUIRK_SLOW_UNALIGNED;
        p->cache_line_bytes = 64;
        p->uarch_name = "intel-core2";
      } else if (mod == 28 || mod == 38 || mod == 39 || mod == 53 || mod == 54) {
        /* Early Atom Bonnell / Saltwell: in-order */
        q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED;
        p->cache_line_bytes = 64;
        p->uarch_name = "intel-atom-inorder";
      } else {
        /* Nehalem (26) and newer modern Intel */
        if (p->cache_line_bytes < 64) {
          p->cache_line_bytes = 64;
        }
        p->uarch_name = "intel-modern";
      }
    } else if (fam == 15) {
      /* Pentium 4 NetBurst (Willamette/Northwood/Prescott) */
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED | RZ_CPU_QUIRK_SPLIT_128;
      p->cache_line_bytes = 64;
      p->uarch_name = "intel-netburst";
    }
  } else if (p->vendor == RZ_CPU_VENDOR_AMD) {
    if (fam == 5) {
      /* K5 / K6 / K6-2 / K6-III: 32B cache line, no HW prefetch */
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED | RZ_CPU_QUIRK_NO_HW_PREFETCH;
      p->cache_line_bytes = 32;
      p->uarch_name = (mod >= 6) ? "amd-k6" : "amd-k5";
    } else if (fam == 6) {
      /* K7 Athlon / Athlon XP / Duron: 64B cache line */
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED;
      p->cache_line_bytes = 64;
      p->uarch_name = "amd-k7";
    } else if (fam == 15) {
      /* K8 Athlon 64 / Opteron: 64B cache line, 64-bit split SSE2 pipes */
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED | RZ_CPU_QUIRK_SPLIT_128;
      p->cache_line_bytes = 64;
      p->uarch_name = "amd-k8";
    } else if (fam >= 23) {
      if (p->cache_line_bytes < 64) {
        p->cache_line_bytes = 64;
      }
      p->uarch_name = "amd-zen";
    } else {
      if (p->cache_line_bytes < 64) {
        p->cache_line_bytes = 64;
      }
      p->uarch_name = "amd-modern";
    }
  } else if (p->vendor == RZ_CPU_VENDOR_CENTAUR) {
    if (fam < 6 || (fam == 6 && mod <= 13)) {
      /* WinChip, VIA C3 (Samuel/Ezra/Nehemiah), C7 (Esther): in-order */
      q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED |
           RZ_CPU_QUIRK_NO_HW_PREFETCH;
      p->cache_line_bytes = 32;
      p->uarch_name = "via-centaur";
    } else if (fam == 6 && mod >= 15) {
      /* VIA Nano (Isaiah): out-of-order, SSE2/SSE3 */
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED;
      if (p->cache_line_bytes < 64) {
        p->cache_line_bytes = 64;
      }
      p->uarch_name = "via-nano";
    } else if (fam >= 7) {
      /* Zhaoxin (CentaurHauls family 7+): out-of-order */
      if (p->cache_line_bytes < 64) {
        p->cache_line_bytes = 64;
      }
      p->uarch_name = "zhaoxin";
    } else {
      q |= RZ_CPU_QUIRK_SLOW_UNALIGNED;
      if (p->cache_line_bytes < 64) {
        p->cache_line_bytes = 64;
      }
      p->uarch_name = "via-centaur";
    }
  } else if (p->vendor == RZ_CPU_VENDOR_CYRIX) {
    /* Cyrix 6x86/MII: in-order */
    q |= RZ_CPU_QUIRK_IN_ORDER | RZ_CPU_QUIRK_SLOW_UNALIGNED |
         RZ_CPU_QUIRK_NO_HW_PREFETCH;
    p->cache_line_bytes = 32;
    p->uarch_name = "cyrix";
  } else if (p->vendor == RZ_CPU_VENDOR_TRANSMETA) {
    q |= RZ_CPU_QUIRK_SLOW_UNALIGNED;
    p->cache_line_bytes = 32;
    p->uarch_name = "transmeta";
  } else if (p->vendor == RZ_CPU_VENDOR_ARM) {
    if (p->cache_line_bytes < 64) {
      p->cache_line_bytes = 64;
    }
    p->uarch_name = (p->isa_raw & RZ_CPU_ISA_NEON) ? "arm-neon" : "arm-generic";
  }

  p->quirks = q;
}

/* Apply OS-level XMM/YMM context-save gate to isa_raw -> isa_usable.
 * os_allowed_mask contains the RZ_CPU_ISA_XMM_MASK / RZ_CPU_ISA_YMM_MASK
 * bits verified safe on the running OS (non-XMM bits like CMOV/MMX/3DNOW
 * are always preserved). */
RZ_CPU_STATIC_FN void
rz_cpu_apply_os_gates(RZCpuProfile *p, unsigned int os_allowed_mask)
{
  unsigned int non_os_gated;

  if (!p) {
    return;
  }
  non_os_gated = ~(RZ_CPU_ISA_XMM_MASK | RZ_CPU_ISA_YMM_MASK);
  p->isa_usable = p->isa_raw & (non_os_gated | os_allowed_mask);
}

/* Compute effective usable ISA after applying user/pref tier cap and
 * legacy gfx.mmx.enabled kill-switch. */
RZ_CPU_STATIC_FN unsigned int
rz_cpu_effective_isa(const RZCpuProfile *p, int tier_override, int mmx_pref_enabled)
{
  unsigned int isa;

  if (!p) {
    return RZ_CPU_ISA_NONE;
  }
  isa = p->isa_usable;

  if (tier_override == RZ_CPU_TIER_SCALAR) {
    return isa & RZ_CPU_ISA_CMOV;
  }
  if (tier_override == RZ_CPU_TIER_MMX) {
    isa &= ~(RZ_CPU_ISA_XMM_MASK | RZ_CPU_ISA_YMM_MASK);
  } else if (tier_override == RZ_CPU_TIER_SSE2) {
    isa &= ~(RZ_CPU_ISA_SSE3 | RZ_CPU_ISA_SSSE3 | RZ_CPU_ISA_SSE4_1 |
             RZ_CPU_ISA_YMM_MASK);
  }

  if (!mmx_pref_enabled) {
    isa &= ~(RZ_CPU_ISA_MMX | RZ_CPU_ISA_MMXEXT | RZ_CPU_ISA_3DNOW);
  }
  return isa;
}

/* Parse tier string ("auto", "scalar", "mmx", "sse2", "avx2"). */
RZ_CPU_STATIC_FN int
rz_cpu_parse_tier_name(const char *name)
{
  if (!name || !name[0] || strcmp(name, "auto") == 0) {
    return RZ_CPU_TIER_AUTO;
  }
  if (strcmp(name, "scalar") == 0 || strcmp(name, "none") == 0) {
    return RZ_CPU_TIER_SCALAR;
  }
  if (strcmp(name, "mmx") == 0) {
    return RZ_CPU_TIER_MMX;
  }
  if (strcmp(name, "sse2") == 0) {
    return RZ_CPU_TIER_SSE2;
  }
  if (strcmp(name, "avx2") == 0) {
    return RZ_CPU_TIER_AVX2;
  }
  return RZ_CPU_TIER_AUTO;
}

/* Internal x86 CPUID wrapper (PIC-safe on i386, VC6-safe, 486-safe). */
#if (defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))) || \
    (defined(_MSC_VER) && defined(_M_IX86))

RZ_CPU_STATIC_FN int
rz_cpu_x86_has_cpuid(void)
{
#if defined(__x86_64__)
  return 1;
#elif defined(_MSC_VER) && defined(_M_IX86)
  unsigned int changed = 0;
  __asm {
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 0x00200000
    push eax
    popfd
    pushfd
    pop eax
    push ecx
    popfd
    xor eax, ecx
    mov changed, eax
  }
  return (changed & 0x00200000u) ? 1 : 0;
#elif defined(__GNUC__) && defined(__i386__)
  unsigned int fl1 = 0;
  unsigned int fl2 = 0;
  __asm__ __volatile__(
    "pushfl\n\t"
    "popl %0\n\t"
    "movl %0, %1\n\t"
    "xorl $0x00200000, %0\n\t"
    "pushl %0\n\t"
    "popfl\n\t"
    "pushfl\n\t"
    "popl %0\n\t"
    "pushl %1\n\t"
    "popfl\n\t"
    : "=&r"(fl1), "=&r"(fl2)
    :
    : "cc"
  );
  return ((fl1 ^ fl2) & 0x00200000u) ? 1 : 0;
#else
  return 0;
#endif
}

RZ_CPU_STATIC_FN void
rz_cpu_x86_cpuid(unsigned int leaf, unsigned int subleaf,
                 unsigned int *a, unsigned int *b,
                 unsigned int *c, unsigned int *d)
{
  unsigned int ra = 0;
  unsigned int rb = 0;
  unsigned int rc = 0;
  unsigned int rd = 0;
#if defined(_MSC_VER) && defined(_M_IX86)
  __asm {
    mov eax, leaf
    mov ecx, subleaf
    cpuid
    mov ra, eax
    mov rb, ebx
    mov rc, ecx
    mov rd, edx
  }
#elif defined(__GNUC__) && defined(__i386__)
  __asm__ __volatile__(
    "xchgl %%ebx, %1\n\t"
    "cpuid\n\t"
    "xchgl %%ebx, %1\n\t"
    : "=a"(ra), "=&r"(rb), "=c"(rc), "=d"(rd)
    : "0"(leaf), "2"(subleaf)
  );
#elif defined(__GNUC__) && defined(__x86_64__)
  __asm__ __volatile__(
    "cpuid\n\t"
    : "=a"(ra), "=b"(rb), "=c"(rc), "=d"(rd)
    : "0"(leaf), "2"(subleaf)
  );
#endif
  if (a) *a = ra;
  if (b) *b = rb;
  if (c) *c = rc;
  if (d) *d = rd;
}

RZ_CPU_STATIC_FN unsigned int
rz_cpu_x86_xgetbv0(void)
{
#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
  unsigned int lo = 0;
  unsigned int hi = 0;
  /* Emit raw bytes for xgetbv (0f 01 d0) so older assemblers do not fail. */
  __asm__ __volatile__(
    ".byte 0x0f, 0x01, 0xd0"
    : "=a"(lo), "=d"(hi)
    : "c"(0)
  );
  (void)hi;
  return lo;
#else
  return 0;
#endif
}

#endif /* x86 */

/* Probe hardware CPUID/architecture profile without OS-specific headers.
 * On non-Win32 platforms (Linux/BSD/macOS/x86_64), OS XMM support is enabled
 * automatically. On Win32, callers that can include <windows.h> should also
 * call rz_cpu_apply_os_gates() with verified OS XMM/YMM support; until then,
 * Win32 isa_usable conservatively masks out XMM/YMM (Win95-safe default). */
RZ_CPU_STATIC_FN void
rz_cpu_probe_raw(RZCpuProfile *out)
{
  if (!out) {
    return;
  }
  memset(out, 0, sizeof(*out));
  out->vendor = RZ_CPU_VENDOR_UNKNOWN;
  out->cache_line_bytes = 32;
  out->uarch_name = "generic";

#if (defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))) || \
    (defined(_MSC_VER) && defined(_M_IX86))
  {
    unsigned int maxLeaf = 0;
    unsigned int maxExtLeaf = 0;
    unsigned int eax = 0;
    unsigned int ebx = 0;
    unsigned int ecx = 0;
    unsigned int edx = 0;
    unsigned int osMask = 0;

    if (!rz_cpu_x86_has_cpuid()) {
      out->quirks = RZ_CPU_QUIRK_NO_CPUID;
      rz_cpu_classify_quirks(out);
      return;
    }

    rz_cpu_x86_cpuid(0, 0, &maxLeaf, &ebx, &ecx, &edx);
    memcpy(out->vendor_str + 0, &ebx, 4);
    memcpy(out->vendor_str + 4, &edx, 4);
    memcpy(out->vendor_str + 8, &ecx, 4);
    out->vendor_str[12] = '\0';

    if (strcmp(out->vendor_str, "GenuineIntel") == 0) {
      out->vendor = RZ_CPU_VENDOR_INTEL;
    } else if (strcmp(out->vendor_str, "AuthenticAMD") == 0) {
      out->vendor = RZ_CPU_VENDOR_AMD;
    } else if (strcmp(out->vendor_str, "CyrixInstead") == 0) {
      out->vendor = RZ_CPU_VENDOR_CYRIX;
    } else if (strcmp(out->vendor_str, "CentaurHauls") == 0) {
      out->vendor = RZ_CPU_VENDOR_CENTAUR;
    } else if (strcmp(out->vendor_str, "GenuineTMx86") == 0) {
      out->vendor = RZ_CPU_VENDOR_TRANSMETA;
    } else {
      out->vendor = RZ_CPU_VENDOR_OTHER;
    }

    if (maxLeaf >= 1) {
      unsigned int baseFam;
      unsigned int baseMod;
      unsigned int extFam;
      unsigned int extMod;
      unsigned int clflush;

      rz_cpu_x86_cpuid(1, 0, &eax, &ebx, &ecx, &edx);
      out->stepping = eax & 0xFu;
      baseMod = (eax >> 4) & 0xFu;
      baseFam = (eax >> 8) & 0xFu;
      extMod = (eax >> 16) & 0xFu;
      extFam = (eax >> 20) & 0xFFu;

      out->family = (baseFam == 0xFu) ? (baseFam + extFam) : baseFam;
      out->model = (baseFam == 0x6u || baseFam == 0xFu)
                     ? ((extMod << 4) | baseMod)
                     : baseMod;

      clflush = ((ebx >> 8) & 0xFFu) * 8u;
      if ((edx & (1u << 19)) && clflush >= 16u && clflush <= 256u) {
        out->cache_line_bytes = clflush;
      }

      if (edx & (1u << 15)) out->isa_raw |= RZ_CPU_ISA_CMOV;
      if (edx & (1u << 23)) out->isa_raw |= RZ_CPU_ISA_MMX;
      if (edx & (1u << 25)) out->isa_raw |= (RZ_CPU_ISA_SSE | RZ_CPU_ISA_MMXEXT);
      if (edx & (1u << 26)) out->isa_raw |= RZ_CPU_ISA_SSE2;
      if (ecx & (1u << 0))  out->isa_raw |= RZ_CPU_ISA_SSE3;
      if (ecx & (1u << 9))  out->isa_raw |= RZ_CPU_ISA_SSSE3;
      if (ecx & (1u << 19)) out->isa_raw |= RZ_CPU_ISA_SSE4_1;

      /* AVX / AVX2 require OSXSAVE (ECX bit 27) + XCR0 XMM/YMM bits (0x6) */
      if ((ecx & (1u << 27)) && (ecx & (1u << 28))) {
        unsigned int xcr0 = rz_cpu_x86_xgetbv0();
        if ((xcr0 & 0x6u) == 0x6u) {
          out->isa_raw |= RZ_CPU_ISA_AVX;
          osMask |= RZ_CPU_ISA_YMM_MASK;
          if (maxLeaf >= 7) {
            unsigned int a7 = 0, b7 = 0, c7 = 0, d7 = 0;
            rz_cpu_x86_cpuid(7, 0, &a7, &b7, &c7, &d7);
            if (b7 & (1u << 5)) {
              out->isa_raw |= RZ_CPU_ISA_AVX2;
            }
          }
        }
      }
    }

    /* Extended CPUID for AMD MMXEXT / 3DNow! */
    rz_cpu_x86_cpuid(0x80000000u, 0, &maxExtLeaf, &ebx, &ecx, &edx);
    if (maxExtLeaf >= 0x80000001u) {
      rz_cpu_x86_cpuid(0x80000001u, 0, &eax, &ebx, &ecx, &edx);
      if (out->vendor == RZ_CPU_VENDOR_AMD) {
        if (edx & (1u << 22)) out->isa_raw |= RZ_CPU_ISA_MMXEXT;
        if (edx & (1u << 31)) out->isa_raw |= RZ_CPU_ISA_3DNOW;
      }
    }

#if !defined(_WIN32) || defined(_WIN64)
    /* Modern POSIX / x86_64 OSes always preserve XMM state on context switch */
    osMask |= RZ_CPU_ISA_XMM_MASK;
#endif

    rz_cpu_apply_os_gates(out, osMask);
    rz_cpu_classify_quirks(out);
  }
#elif defined(__aarch64__) || defined(__ARM_NEON) || defined(__ARM_NEON__)
  out->vendor = RZ_CPU_VENDOR_ARM;
  strcpy(out->vendor_str, "ARM");
  out->isa_raw = RZ_CPU_ISA_NEON;
  out->isa_usable = RZ_CPU_ISA_NEON;
  out->cache_line_bytes = 64;
  rz_cpu_classify_quirks(out);
#else
  rz_cpu_classify_quirks(out);
#endif
}

#ifdef __cplusplus
}
#endif

#endif /* rz_cpu_caps_h___ */
