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

#include "nsRZKernelDispatch.h"
#include "nsCPUDetect.h"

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

void RZ_BlendSingleImage_MMX(PRUint32 aOpacity256,
                             PRInt32 aNumLines,
                             PRInt32 aNumBytes,
                             const PRUint8 *aSImage,
                             PRUint8 *aDImage,
                             PRInt32 aSLSpan,
                             PRInt32 aDLSpan);

void RZ_BlendDualImage_MMX(PRUint32 aOpacity256,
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

static PRBool gGfxOpsInitialized = PR_FALSE;
static RZGfxKernelOps gGfxOps;

extern "C" NS_GFX_(void)
RZ_InitGfxKernelOpsForProfile(RZGfxKernelOps *aOut,
                              PRUint32 aIsaMask,
                              PRUint32 aQuirks)
{
  if (!aOut) {
    return;
  }

  /* Tier 0: Guaranteed portable C89 scalar reference */
  aOut->blend_single      = RZ_BlendSingleImage_Scalar;
  aOut->blend_dual        = RZ_BlendDualImage_Scalar;
  aOut->blend_single_tier = "scalar";
  aOut->blend_dual_tier   = "scalar";
  aOut->active_isa        = aIsaMask;
  aOut->active_quirks     = aQuirks;

#if defined(__GNUC__) && (defined(__i386__) || defined(_M_IX86))
  /* Tier 1: 32-bit x86 MMX (compiled in isolated nsBlender_mmx.c with -mmmx) */
  if (aIsaMask & RZ_CPU_ISA_MMX) {
    aOut->blend_single      = RZ_BlendSingleImage_MMX;
    aOut->blend_dual        = RZ_BlendDualImage_MMX;
    aOut->blend_single_tier = "mmx";
    aOut->blend_dual_tier   = "mmx";
  }
#endif

#if defined(__GNUC__) && (defined(__i386__) || defined(__x86_64__))
  /* Tier 2: x86/x86_64 SSE2 (isolated nsBlender_sse2.c with -msse2).
   * Requires both CPUID SSE2 and verified OS XMM state preservation. */
  if (aIsaMask & RZ_CPU_ISA_SSE2) {
    aOut->blend_single      = RZ_BlendSingleImage_SSE2;
    aOut->blend_dual        = RZ_BlendDualImage_SSE2;
    aOut->blend_single_tier = "sse2";
    aOut->blend_dual_tier   = "sse2";
  }
#endif
}

extern "C" NS_GFX_(const RZGfxKernelOps*)
RZ_GetGfxKernelOps(void)
{
  if (!gGfxOpsInitialized) {
    RZ_InitGfxKernelOpsForProfile(&gGfxOps,
                                  RZ_GetEffectiveISA(),
                                  RZ_GetCpuQuirks());
    gGfxOpsInitialized = PR_TRUE;
  }
  return &gGfxOps;
}

extern "C" NS_GFX_(void)
RZ_InvalidateGfxKernelOps(void)
{
  gGfxOpsInitialized = PR_FALSE;
}
