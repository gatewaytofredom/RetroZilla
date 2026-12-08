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
 * The Original Code is RetroZilla per-platform kernel dispatch table.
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

#ifndef nsRZKernelDispatch_h___
#define nsRZKernelDispatch_h___

#include "gfxCore.h"
#include "prtypes.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*RZBlendSingleFn)(PRUint32 aOpacity256,
                                PRInt32 aNumLines,
                                PRInt32 aNumBytes,
                                const PRUint8 *aSImage,
                                PRUint8 *aDImage,
                                PRInt32 aSLSpan,
                                PRInt32 aDLSpan);

typedef void (*RZBlendDualFn)(PRUint32 aOpacity256,
                              PRInt32 aNumLines,
                              PRInt32 aNumBytes,
                              const PRUint8 *aSImage,
                              PRUint8 *aDImage,
                              const PRUint8 *aSecondSImage,
                              PRInt32 aSLSpan,
                              PRInt32 aDLSpan);

/* Cascading function-pointer table populated once from CPU ISA + microarch
 * quirks + pref overrides. Hot paths call ops->blend_single(...) directly
 * with zero per-call CPUID/pref branching. */
typedef struct RZGfxKernelOps {
  RZBlendSingleFn blend_single;
  RZBlendDualFn   blend_dual;
  const char     *blend_single_tier;
  const char     *blend_dual_tier;
  PRUint32        active_isa;
  PRUint32        active_quirks;
} RZGfxKernelOps;

/* Returns the active process-wide kernel dispatch table (lazy-initialized,
 * automatically refreshed when RZ_RefreshPerfPrefs() is called). */
NS_GFX_(const RZGfxKernelOps*) RZ_GetGfxKernelOps(void);

/* Pure profile-to-vtable resolver (cascades scalar -> mmx -> sse2 -> ...
 * honoring ISA legality and microarchitecture quirks). Exposed for tests. */
NS_GFX_(void) RZ_InitGfxKernelOpsForProfile(RZGfxKernelOps *aOut,
                                            PRUint32 aIsaMask,
                                            PRUint32 aQuirks);

/* Invalidates the cached global dispatch table (called by RZ_RefreshPerfPrefs). */
NS_GFX_(void) RZ_InvalidateGfxKernelOps(void);

#ifdef __cplusplus
}
#endif

#endif /* nsRZKernelDispatch_h___ */
