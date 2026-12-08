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
 * The Original Code is RetroZilla hardware capability detection code.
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

#ifndef nsHardwareCaps_h___
#define nsHardwareCaps_h___

#include "gfxCore.h"
#include "rz_os_caps.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Bitmask constants for RZ_GetYUVOverlayFourCCMask() */
#define RZ_FOURCC_YUY2  (1u << 0)
#define RZ_FOURCC_UYVY  (1u << 1)
#define RZ_FOURCC_YV12  (1u << 2)

/* Bitmask constants for RZ_GetGPUQuirks() */
#define RZ_GPU_QUIRK_NONE         0u
#define RZ_GPU_QUIRK_NO_FOG       (1u << 0)  /* e.g. ATI Rage Pro/LT Pro software fog fallback */
#define RZ_GPU_QUIRK_PREFER_RGB5  (1u << 1)  /* Prefer 16-bit GL_RGB5 textures (low VRAM / 16bpp) */
#define RZ_GPU_QUIRK_NO_NPOT      (1u << 2)  /* Power-of-two textures required */

/* Low-RAM threshold in megabytes (192 MB covers 64/96/128/160/192 MB retro machines). */
#define RZ_LOW_RAM_THRESHOLD_MB   192u

/* Returns detected physical RAM in MB (0 if unknown). */
NS_GFX_(PRUint32) RZ_GetPhysicalMemoryMB(void);

/* Returns primary display color depth in bits-per-pixel (0 if unknown). */
NS_GFX_(PRUint32) RZ_GetDisplayBPP(void);

/* Returns PR_TRUE if primary display is <= 16 bpp (e.g., 8/15/16-bit). */
NS_GFX_(PRBool) RZ_IsLowColorDisplay(void);

/* Returns PR_TRUE if running inside a Windows Remote Desktop / Terminal Services session. */
NS_GFX_(PRBool) RZ_IsRemoteSession(void);

/* Tri-state pref ("auto"/"true"/"false") resolved: memory.low_ram_mode.
 * In "auto", returns PR_TRUE when physical RAM is known and <= 192 MB. */
NS_GFX_(PRBool) RZ_IsLowRAMMode(void);

/* Tri-state pref ("auto"/"true"/"false") resolved: gfx.rdp.optimize.
 * In "auto", returns RZ_IsRemoteSession(). */
NS_GFX_(PRBool) RZ_IsRDPOptimizeEnabled(void);

/* Tri-state pref ("auto"/"true"/"false") resolved: image.jpeg.fast_dct.
 * In "auto", returns PR_TRUE when RZ_IsLowRAMMode() or RZ_IsLowColorDisplay(). */
NS_GFX_(PRBool) RZ_UseFastJPEGDCT(void);

/* DirectDraw hardware YUV overlay tier (gfx.ddraw.yuv_overlay: "auto"/"true"/"false").
 * Dynamically probes ddraw.dll (Win95+ safe, skipped in RDP). */
NS_GFX_(PRBool) RZ_HasHardwareYUVOverlay(void);
NS_GFX_(PRUint32) RZ_GetYUVOverlayFourCCMask(void);

/* DirectSound hardware audio DSP tier (media.dsound.hardware_dsp: "auto"/"true"/"false").
 * Dynamically probes dsound.dll for hardware mixing buffers (skipped in RDP). */
NS_GFX_(PRBool) RZ_HasHardwareAudioDSP(void);

/* Hardware OpenGL 1.1+ tier + per-GPU quirk table (gfx.opengl.accel: "auto"/"true"/"false").
 * Lazy-probed via opengl32.dll only when queried; skipped in RDP & Microsoft GDI Generic. */
NS_GFX_(PRBool) RZ_HasHardwareOpenGL(void);
NS_GFX_(PRUint32) RZ_GetGPUQuirks(void);

/* Forces re-reading cached hardware-caps prefs on next query. */
NS_GFX_(void) RZ_RefreshHardwareCapsPrefs(void);

/* Returns the unified 4-tier adaptive resource profile derived from
 * (phys_ram_mb, RZCpuProfile, display_bpp, os_tier) and overridable via
 * browser.resource.profile ("auto", "tiny", "retro", "standard", "modern"). */
NS_GFX_(const RZResourceProfile*) RZ_GetResourceProfile(void);

/* Returns the active RZ_RES_TIER_* (TINY, RETRO, STANDARD, MODERN). */
NS_GFX_(PRUint32) RZ_GetResourceTier(void);

#ifdef __cplusplus
}
#endif

#endif /* nsHardwareCaps_h___ */
