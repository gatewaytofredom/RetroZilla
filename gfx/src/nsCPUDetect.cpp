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

#include "nsCPUDetect.h"
#include "nsCOMPtr.h"
#include "nsIPrefService.h"
#include "nsIPrefBranch.h"
#include "nsServiceManagerUtils.h"
#include "nsMemory.h"

#ifdef XP_WIN
#include <windows.h>
#ifndef PF_XMMI_INSTRUCTIONS_AVAILABLE
#define PF_XMMI_INSTRUCTIONS_AVAILABLE 6
#endif
#ifndef PF_XMMI64_INSTRUCTIONS_AVAILABLE
#define PF_XMMI64_INSTRUCTIONS_AVAILABLE 10
#endif
#endif

/* Internal hook implemented in nsRZKernelDispatch.cpp to invalidate cached
 * function-pointer tables when prefs are refreshed. */
extern "C" void RZ_InvalidateGfxKernelOps(void);

static PRBool gCpuProbed = PR_FALSE;
static RZCpuProfile gCpuProfile;

/* Cached pref values: -1 = uninitialized */
static PRInt32 gPrefMMXEnabled = -1;
static PRInt32 gPrefScratchDIBEnabled = -1;
static PRInt32 gPrefCpuTier = -1;

#ifdef XP_WIN
typedef BOOL (WINAPI *RZIsProcessorFeaturePresentFn)(DWORD);

static PRUint32
RZ_ProbeWin32OSSSEMask(const RZCpuProfile *aProfile)
{
  /* Win95 and unpatched NT4 do not save/restore XMM registers on context
   * switch, even on a Pentium III. Query kernel32!IsProcessorFeaturePresent
   * dynamically via GetProcAddress (Win95-safe: missing export returns 0). */
  HMODULE hKernel = ::GetModuleHandleA("kernel32.dll");
  if (!hKernel) {
    return 0;
  }
  RZIsProcessorFeaturePresentFn pIsFeature =
    (RZIsProcessorFeaturePresentFn)::GetProcAddress(hKernel,
                                                    "IsProcessorFeaturePresent");
  if (!pIsFeature) {
    return 0;
  }

  PRUint32 mask = 0;
  if (pIsFeature(PF_XMMI_INSTRUCTIONS_AVAILABLE)) {
    mask |= RZ_CPU_ISA_SSE;
  }
  if (pIsFeature(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) {
    mask |= (RZ_CPU_ISA_SSE | RZ_CPU_ISA_SSE2 | RZ_CPU_ISA_SSE3 |
             RZ_CPU_ISA_SSSE3 | RZ_CPU_ISA_SSE4_1);
  }
  /* Preserve YMM mask if rz_cpu_probe_raw already verified OSXSAVE + XCR0 */
  if (aProfile && (aProfile->isa_usable & RZ_CPU_ISA_YMM_MASK)) {
    mask |= (aProfile->isa_usable & RZ_CPU_ISA_YMM_MASK);
  }
  return mask;
}
#endif

static void
RZ_EnsureCpuProbed(void)
{
  if (gCpuProbed) {
    return;
  }
  rz_cpu_probe_raw(&gCpuProfile);
#ifdef XP_WIN
#ifndef _WIN64
  rz_cpu_apply_os_gates(&gCpuProfile, RZ_ProbeWin32OSSSEMask(&gCpuProfile));
#endif
#endif
  gCpuProbed = PR_TRUE;
}

static void
RZ_LoadPerfPrefs(void)
{
  nsCOMPtr<nsIPrefService> prefs(do_GetService(NS_PREFSERVICE_CONTRACTID));
  if (!prefs) {
    return;
  }
  nsCOMPtr<nsIPrefBranch> branch;
  if (NS_FAILED(prefs->GetBranch(nsnull, getter_AddRefs(branch))) || !branch) {
    return;
  }

  PRBool val = PR_TRUE;
  if (NS_SUCCEEDED(branch->GetBoolPref("gfx.mmx.enabled", &val))) {
    gPrefMMXEnabled = val ? 1 : 0;
  } else {
    gPrefMMXEnabled = 1;
  }

  val = PR_TRUE;
  if (NS_SUCCEEDED(branch->GetBoolPref("gfx.win32.scratch_dib.enabled", &val))) {
    gPrefScratchDIBEnabled = val ? 1 : 0;
  } else {
    gPrefScratchDIBEnabled = 1;
  }

  char *tierStr = nsnull;
  if (NS_SUCCEEDED(branch->GetCharPref("gfx.cpu.tier", &tierStr)) && tierStr) {
    gPrefCpuTier = rz_cpu_parse_tier_name(tierStr);
    nsMemory::Free(tierStr);
  } else {
    gPrefCpuTier = RZ_CPU_TIER_AUTO;
  }
}

extern "C" NS_GFX_(const RZCpuProfile*)
RZ_GetCpuProfile(void)
{
  RZ_EnsureCpuProbed();
  return &gCpuProfile;
}

extern "C" NS_GFX_(PRUint32)
RZ_GetEffectiveISA(void)
{
  RZ_EnsureCpuProbed();
  if (gPrefMMXEnabled < 0 || gPrefCpuTier < 0) {
    RZ_LoadPerfPrefs();
  }
  int tier = (gPrefCpuTier < 0) ? RZ_CPU_TIER_AUTO : (int)gPrefCpuTier;
  int mmxOn = (gPrefMMXEnabled < 0) ? 1 : (int)gPrefMMXEnabled;
  return (PRUint32)rz_cpu_effective_isa(&gCpuProfile, tier, mmxOn);
}

extern "C" NS_GFX_(PRUint32)
RZ_GetCpuQuirks(void)
{
  RZ_EnsureCpuProbed();
  return (PRUint32)gCpuProfile.quirks;
}

extern "C" NS_GFX_(PRUint32)
RZ_GetCacheLineBytes(void)
{
  RZ_EnsureCpuProbed();
  return (PRUint32)gCpuProfile.cache_line_bytes;
}

extern "C" NS_GFX_(PRBool)
RZ_HasUsableISA(PRUint32 aIsaMask)
{
  if (aIsaMask == 0) {
    return PR_TRUE;
  }
  return ((RZ_GetEffectiveISA() & aIsaMask) == aIsaMask) ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(const char*)
RZ_GetEffectiveTierName(void)
{
  PRUint32 isa = RZ_GetEffectiveISA();
  if (isa & RZ_CPU_ISA_AVX2) {
    return "avx2";
  }
  if (isa & RZ_CPU_ISA_SSE2) {
    return "sse2";
  }
  if (isa & RZ_CPU_ISA_NEON) {
    return "neon";
  }
  if (isa & RZ_CPU_ISA_MMX) {
    return "mmx";
  }
  return "scalar";
}

extern "C" NS_GFX_(PRBool)
RZ_HasMMX(void)
{
  RZ_EnsureCpuProbed();
  return (gCpuProfile.isa_usable & RZ_CPU_ISA_MMX) ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_HasCMOV(void)
{
  RZ_EnsureCpuProbed();
  return (gCpuProfile.isa_usable & RZ_CPU_ISA_CMOV) ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_IsMMXEnabled(void)
{
  return RZ_HasUsableISA(RZ_CPU_ISA_MMX);
}

extern "C" NS_GFX_(PRBool)
RZ_IsScratchDIBEnabled(void)
{
  if (gPrefScratchDIBEnabled < 0) {
    RZ_LoadPerfPrefs();
    if (gPrefScratchDIBEnabled < 0) {
      return PR_TRUE;
    }
  }
  return gPrefScratchDIBEnabled ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(void)
RZ_RefreshPerfPrefs(void)
{
  gPrefMMXEnabled = -1;
  gPrefScratchDIBEnabled = -1;
  gPrefCpuTier = -1;
  RZ_InvalidateGfxKernelOps();
}
