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
 * The Original Code is RetroZilla performance optimization code.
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

#ifndef nsCPUDetect_h___
#define nsCPUDetect_h___

#include "gfxCore.h"
#include "rz_cpu_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the cached host CPU profile (ISA bits, OS-gated usable ISA,
 * microarchitecture quirks, cache-line size, and uarch diagnostic label). */
NS_GFX_(const RZCpuProfile*) RZ_GetCpuProfile(void);

/* Returns the effective RZ_CPU_ISA_* bitmask after applying OS gates,
 * pref gfx.cpu.tier ("auto"/"scalar"/"mmx"/"sse2"/"avx2"), and
 * legacy pref gfx.mmx.enabled. */
NS_GFX_(PRUint32) RZ_GetEffectiveISA(void);

/* Returns the RZ_CPU_QUIRK_* microarchitecture quirk bitmask. */
NS_GFX_(PRUint32) RZ_GetCpuQuirks(void);

/* Returns the detected L1 cache-line size in bytes (e.g. 16, 32, or 64). */
NS_GFX_(PRUint32) RZ_GetCacheLineBytes(void);

/* Returns PR_TRUE if every bit in aIsaMask is present in RZ_GetEffectiveISA(). */
NS_GFX_(PRBool) RZ_HasUsableISA(PRUint32 aIsaMask);

/* Returns a human-readable tier label ("scalar", "mmx", "sse2", "avx2", "neon"). */
NS_GFX_(const char*) RZ_GetEffectiveTierName(void);

/* Returns PR_TRUE if the host CPU supports MMX (CPUID leaf 1 EDX bit 23).
 * Safe on 486/early Pentium (checks EFLAGS.ID before CPUID) and non-x86. */
NS_GFX_(PRBool) RZ_HasMMX(void);

/* Returns PR_TRUE if the host CPU supports CMOV (CPUID leaf 1 EDX bit 15). */
NS_GFX_(PRBool) RZ_HasCMOV(void);

/* Returns PR_TRUE if MMX is usable AND enabled by gfx.mmx.enabled / gfx.cpu.tier. */
NS_GFX_(PRBool) RZ_IsMMXEnabled(void);

/* Returns PR_TRUE if pref gfx.win32.scratch_dib.enabled is true. */
NS_GFX_(PRBool) RZ_IsScratchDIBEnabled(void);

/* Forces re-reading cached optimization prefs and kernel dispatch tables. */
NS_GFX_(void) RZ_RefreshPerfPrefs(void);

#ifdef __cplusplus
}
#endif

#endif /* nsCPUDetect_h___ */
