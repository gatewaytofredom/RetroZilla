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

/* Cached CPU feature flags: -1 = uninitialized, 0 = false, 1 = true */
static PRInt32 gHasMMX = -1;
static PRInt32 gHasCMOV = -1;

/* Cached pref values: -1 = uninitialized, 0 = false, 1 = true */
static PRInt32 gPrefMMXEnabled = -1;
static PRInt32 gPrefScratchDIBEnabled = -1;

static void
RZ_DetectCPUFeatures(void)
{
  PRUint32 edxFeatures = 0;

#if defined(_MSC_VER) && defined(_M_IX86)
  /* VC6 / MSVC x86: check EFLAGS.ID (bit 21) before executing CPUID */
  __asm {
    pushfd
    pop eax
    mov ecx, eax
    xor eax, 0x00200000
    push eax
    popfd
    pushfd
    pop eax
    xor eax, ecx
    jz no_cpuid
    xor eax, eax
    cpuid
    cmp eax, 1
    jb no_cpuid
    mov eax, 1
    cpuid
    mov edxFeatures, edx
  no_cpuid:
  }
#elif defined(__GNUC__) && defined(__i386__)
  /* GCC / MinGW 32-bit x86: PIC-safe (preserves %ebx) and 486-safe */
  PRUint32 fl1 = 0, fl2 = 0;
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
  if ((fl1 ^ fl2) & 0x00200000u) {
    PRUint32 maxLeaf = 0;
    PRUint32 dummyB = 0, dummyC = 0, dummyD = 0;
    __asm__ __volatile__(
      "xchgl %%ebx, %1\n\t"
      "cpuid\n\t"
      "xchgl %%ebx, %1\n\t"
      : "=a"(maxLeaf), "=&r"(dummyB), "=c"(dummyC), "=d"(dummyD)
      : "0"(0)
    );
    if (maxLeaf >= 1) {
      PRUint32 dummyA = 1;
      __asm__ __volatile__(
        "xchgl %%ebx, %1\n\t"
        "cpuid\n\t"
        "xchgl %%ebx, %1\n\t"
        : "=a"(dummyA), "=&r"(dummyB), "=c"(dummyC), "=d"(edxFeatures)
        : "0"(1)
      );
    }
  }
#elif defined(__GNUC__) && defined(__x86_64__)
  PRUint32 dummyA = 1, dummyB = 0, dummyC = 0;
  __asm__ __volatile__(
    "cpuid\n\t"
    : "=a"(dummyA), "=b"(dummyB), "=c"(dummyC), "=d"(edxFeatures)
    : "0"(1)
  );
#endif

  gHasMMX = (edxFeatures & (1u << 23)) ? 1 : 0;
  gHasCMOV = (edxFeatures & (1u << 15)) ? 1 : 0;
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
}

extern "C" NS_GFX_(PRBool)
RZ_HasMMX(void)
{
  if (gHasMMX < 0) {
    RZ_DetectCPUFeatures();
  }
  return gHasMMX ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_HasCMOV(void)
{
  if (gHasCMOV < 0) {
    RZ_DetectCPUFeatures();
  }
  return gHasCMOV ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_IsMMXEnabled(void)
{
  if (!RZ_HasMMX()) {
    return PR_FALSE;
  }
  if (gPrefMMXEnabled < 0) {
    RZ_LoadPerfPrefs();
    if (gPrefMMXEnabled < 0) {
      return PR_TRUE;
    }
  }
  return gPrefMMXEnabled ? PR_TRUE : PR_FALSE;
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
}
