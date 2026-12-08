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
 * The Original Code is RetroZilla per-platform OS capability detection.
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

#ifndef rz_os_caps_h___
#define rz_os_caps_h___

/* Zero-dependency strict C89 OS capability & adaptive resource profile header.
 *
 * Shared across all build tiers (config, gfx, netwerk, layout, tests) so
 * OS version tier classification, dynamic OS API capability flags, and the
 * 4-tier RZResourceProfile live in one place with no <windows.h> dependency.
 */

#include <string.h>
#include "rz_cpu_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__)
#define RZ_OS_STATIC_FN static __inline__ __attribute__((unused))
#elif defined(_MSC_VER)
#define RZ_OS_STATIC_FN static __inline
#else
#define RZ_OS_STATIC_FN static
#endif

/* ---- OS Tiers ---- */
#define RZ_OS_TIER_UNKNOWN    0u
#define RZ_OS_TIER_WIN95      1u
#define RZ_OS_TIER_WIN98_ME   2u
#define RZ_OS_TIER_WINNT4     3u
#define RZ_OS_TIER_WIN2K      4u
#define RZ_OS_TIER_WINXP      5u
#define RZ_OS_TIER_WINVISTA   6u
#define RZ_OS_TIER_WIN10_PLUS 7u
#define RZ_OS_TIER_LINUX      8u

/* ---- Orthogonal OS API Capability Flags ---- */
#define RZ_OS_API_NONE              0u
#define RZ_OS_API_GLOBAL_MEM_EX     (1u << 0)  /* kernel32!GlobalMemoryStatusEx */
#define RZ_OS_API_IS_PROC_FEATURE   (1u << 1)  /* kernel32!IsProcessorFeaturePresent */
#define RZ_OS_API_ALPHA_BLEND       (1u << 2)  /* msimg32!AlphaBlend */
#define RZ_OS_API_LAYERED_WINDOW    (1u << 3)  /* user32!UpdateLayeredWindow */
#define RZ_OS_API_MULTI_MONITOR     (1u << 4)  /* user32!MonitorFromWindow */
#define RZ_OS_API_UXTHEME           (1u << 5)  /* uxtheme!OpenThemeData */
#define RZ_OS_API_WS_TRIM           (1u << 6)  /* kernel32!SetProcessWorkingSetSize */
#define RZ_OS_API_DEP_POLICY        (1u << 7)  /* kernel32!SetProcessDEPPolicy */
#define RZ_OS_API_HEAP_CORRUPT_TERM (1u << 8)  /* kernel32!HeapSetInformation */
#define RZ_OS_API_RESTRICTED_TOKEN  (1u << 9)  /* advapi32!CreateRestrictedToken */
#define RZ_OS_API_JOB_OBJECT        (1u << 10) /* kernel32!CreateJobObjectA */
#define RZ_OS_API_LINUX_LANDLOCK    (1u << 11) /* Linux Landlock LSM */
#define RZ_OS_API_LINUX_SECCOMP     (1u << 12) /* Linux seccomp-bpf */

/* ---- Unified 4-Tier Adaptive Resource Profile ---- */
#define RZ_RES_TIER_AUTO     0
#define RZ_RES_TIER_TINY     1
#define RZ_RES_TIER_RETRO    2
#define RZ_RES_TIER_STANDARD 3
#define RZ_RES_TIER_MODERN   4

typedef struct RZOsCaps {
  unsigned int os_tier;       /* RZ_OS_TIER_* */
  unsigned int major_version; /* OS major version */
  unsigned int minor_version; /* OS minor version */
  unsigned int build_number;  /* OS build number */
  unsigned int platform_id;   /* Win32 VER_PLATFORM_*, 0 on POSIX */
  unsigned int api_flags;     /* RZ_OS_API_* bitmask */
  unsigned int phys_ram_mb;   /* Physical RAM in MB (0 if unknown) */
  unsigned int display_bpp;   /* Primary display BPP (0 if unknown) */
  unsigned int is_remote;     /* Non-zero if RDP / Terminal Services */
  unsigned int is_64bit;      /* Non-zero if 64-bit process/address space */
  const char  *os_name;       /* Diagnostic OS label */
} RZOsCaps;

typedef struct RZResourceProfile {
  unsigned int tier;                    /* RZ_RES_TIER_TINY..RZ_RES_TIER_MODERN */
  const char  *tier_name;               /* "tiny", "retro", "standard", "modern" */
  unsigned int js_gc_cap_mb;            /* JS GC high-water cap in MB */
  unsigned int frame_arena_chunk_bytes; /* PresShell FrameArena chunk size */
  unsigned int mem_cache_mb;            /* Automatic memory cache cap in MB */
  unsigned int bfcache_max_viewers;     /* Session history max_total_viewers */
  unsigned int ws_trim_idle_sec;        /* Idle working-set trim interval (0=off) */
  unsigned int fast_jpeg_dct;           /* 1 = JDCT_IFAST, 0 = JDCT_ISLOW */
  unsigned int max_http_conns_per_host; /* Persistent HTTP connections per host */
} RZResourceProfile;

RZ_OS_STATIC_FN const char *
rz_os_tier_name(unsigned int tier)
{
  switch (tier) {
    case RZ_OS_TIER_WIN95:      return "win95";
    case RZ_OS_TIER_WIN98_ME:   return "win98-me";
    case RZ_OS_TIER_WINNT4:     return "winnt4";
    case RZ_OS_TIER_WIN2K:      return "win2k";
    case RZ_OS_TIER_WINXP:      return "winxp";
    case RZ_OS_TIER_WINVISTA:   return "winvista";
    case RZ_OS_TIER_WIN10_PLUS: return "win10-plus";
    case RZ_OS_TIER_LINUX:      return "linux";
    default:                    return "unknown";
  }
}

/* Classify Win32 version fields (from RtlGetVersion or GetVersionExA) into
 * RZ_OS_TIER_* and os_name. Pure data function for unit testing. */
RZ_OS_STATIC_FN void
rz_os_classify_win32_version(RZOsCaps *caps,
                             unsigned int platform_id,
                             unsigned int major,
                             unsigned int minor,
                             unsigned int build)
{
  if (!caps) {
    return;
  }
  caps->platform_id = platform_id;
  caps->major_version = major;
  caps->minor_version = minor;
  caps->build_number = build;

  if (platform_id == 1u) {
    /* VER_PLATFORM_WIN32_WINDOWS */
    if (major == 4u && minor == 0u) {
      caps->os_tier = RZ_OS_TIER_WIN95;
    } else if (major == 4u && minor > 0u) {
      caps->os_tier = RZ_OS_TIER_WIN98_ME;
    } else {
      caps->os_tier = RZ_OS_TIER_WIN95;
    }
  } else if (platform_id == 2u) {
    /* VER_PLATFORM_WIN32_NT */
    if (major <= 4u) {
      caps->os_tier = RZ_OS_TIER_WINNT4;
    } else if (major == 5u && minor == 0u) {
      caps->os_tier = RZ_OS_TIER_WIN2K;
    } else if (major == 5u && minor >= 1u) {
      caps->os_tier = RZ_OS_TIER_WINXP;
    } else if (major == 6u) {
      caps->os_tier = RZ_OS_TIER_WINVISTA;
    } else if (major >= 10u) {
      caps->os_tier = RZ_OS_TIER_WIN10_PLUS;
    } else {
      caps->os_tier = RZ_OS_TIER_WINNT4;
    }
  } else {
    caps->os_tier = RZ_OS_TIER_UNKNOWN;
  }

  caps->os_name = rz_os_tier_name(caps->os_tier);
}

/* Parse browser.resource.profile pref ("auto", "tiny", "retro", "standard", "modern"). */
RZ_OS_STATIC_FN int
rz_os_parse_resource_tier(const char *name)
{
  if (!name || !name[0] || strcmp(name, "auto") == 0) {
    return RZ_RES_TIER_AUTO;
  }
  if (strcmp(name, "tiny") == 0) {
    return RZ_RES_TIER_TINY;
  }
  if (strcmp(name, "retro") == 0) {
    return RZ_RES_TIER_RETRO;
  }
  if (strcmp(name, "standard") == 0) {
    return RZ_RES_TIER_STANDARD;
  }
  if (strcmp(name, "modern") == 0) {
    return RZ_RES_TIER_MODERN;
  }
  return RZ_RES_TIER_AUTO;
}

/* Return non-zero if CPU is P5 / Pentium II class or older (no SSE, <= PII). */
RZ_OS_STATIC_FN int
rz_os_cpu_is_p5_or_pii(const RZCpuProfile *cpu)
{
  if (!cpu) {
    return 0;
  }
  if (cpu->quirks & (RZ_CPU_QUIRK_NO_CPUID | RZ_CPU_QUIRK_IN_ORDER)) {
    return 1;
  }
  if (cpu->vendor == RZ_CPU_VENDOR_INTEL) {
    if (cpu->family <= 5u) {
      return 1;
    }
    if (cpu->family == 6u && cpu->model <= 6u) {
      return 1;
    }
  } else if (cpu->vendor == RZ_CPU_VENDOR_AMD) {
    if (cpu->family <= 5u) {
      return 1;
    }
  } else if (cpu->vendor == RZ_CPU_VENDOR_CYRIX ||
             cpu->vendor == RZ_CPU_VENDOR_CENTAUR) {
    if (!(cpu->isa_raw & RZ_CPU_ISA_SSE)) {
      return 1;
    }
  }
  return 0;
}

/* Compute the 4-tier RZResourceProfile from (phys_ram_mb, cpu, display_bpp,
 * os_tier, is_64bit) with optional pref tier override. Pure data function. */
RZ_OS_STATIC_FN void
rz_os_compute_resource_profile(unsigned int phys_ram_mb,
                               const RZCpuProfile *cpu,
                               unsigned int display_bpp,
                               unsigned int os_tier,
                               unsigned int is_64bit,
                               int tier_override,
                               RZResourceProfile *out)
{
  unsigned int tier;
  int has_sse2_plus;

  (void)display_bpp;
  (void)os_tier;

  if (!out) {
    return;
  }
  memset(out, 0, sizeof(*out));

  if (tier_override >= RZ_RES_TIER_TINY &&
      tier_override <= RZ_RES_TIER_MODERN) {
    tier = (unsigned int)tier_override;
  } else if ((phys_ram_mb > 0u && phys_ram_mb <= 192u) ||
             rz_os_cpu_is_p5_or_pii(cpu)) {
    tier = RZ_RES_TIER_TINY;
  } else if (phys_ram_mb > 0u && phys_ram_mb <= 512u) {
    tier = RZ_RES_TIER_RETRO;
  } else if (phys_ram_mb == 0u || phys_ram_mb <= 2048u) {
    tier = RZ_RES_TIER_STANDARD;
  } else {
    has_sse2_plus = 0;
    if (cpu) {
      if (cpu->isa_usable & (RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_NEON)) {
        has_sse2_plus = 1;
      }
    } else if (is_64bit) {
      has_sse2_plus = 1;
    }
    tier = has_sse2_plus ? RZ_RES_TIER_MODERN : RZ_RES_TIER_STANDARD;
  }

  out->tier = tier;
  switch (tier) {
    case RZ_RES_TIER_TINY:
      out->tier_name = "tiny";
      out->js_gc_cap_mb = 32u;
      out->frame_arena_chunk_bytes = 4096u;
      out->mem_cache_mb = 4u;
      out->bfcache_max_viewers = 0u;
      out->ws_trim_idle_sec = 10u;
      out->fast_jpeg_dct = 1u;
      out->max_http_conns_per_host = 4u;
      break;
    case RZ_RES_TIER_RETRO:
      out->tier_name = "retro";
      out->js_gc_cap_mb = 96u;
      out->frame_arena_chunk_bytes = 8192u;
      out->mem_cache_mb = 16u;
      out->bfcache_max_viewers = 2u;
      out->ws_trim_idle_sec = 30u;
      out->fast_jpeg_dct = 0u;
      out->max_http_conns_per_host = 6u;
      break;
    case RZ_RES_TIER_MODERN:
      out->tier_name = "modern";
      out->js_gc_cap_mb = is_64bit ? 4096u : 1536u;
      out->frame_arena_chunk_bytes = 32768u;
      out->mem_cache_mb = 192u;
      out->bfcache_max_viewers = 8u;
      out->ws_trim_idle_sec = 0u;
      out->fast_jpeg_dct = 0u;
      out->max_http_conns_per_host = 8u;
      break;
    case RZ_RES_TIER_STANDARD:
    default:
      out->tier = RZ_RES_TIER_STANDARD;
      out->tier_name = "standard";
      out->js_gc_cap_mb = 384u;
      out->frame_arena_chunk_bytes = 16384u;
      out->mem_cache_mb = 64u;
      out->bfcache_max_viewers = 5u;
      out->ws_trim_idle_sec = 0u;
      out->fast_jpeg_dct = 0u;
      out->max_http_conns_per_host = 8u;
      break;
  }
}

#ifdef __cplusplus
}
#endif

#endif /* rz_os_caps_h___ */
