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

#ifdef __cplusplus
extern "C" {
#endif

/* Returns PR_TRUE if the host CPU supports MMX (CPUID leaf 1 EDX bit 23).
 * Safe on 486/early Pentium (checks EFLAGS.ID before CPUID) and non-x86. */
NS_GFX_(PRBool) RZ_HasMMX(void);

/* Returns PR_TRUE if the host CPU supports CMOV (CPUID leaf 1 EDX bit 15). */
NS_GFX_(PRBool) RZ_HasCMOV(void);

/* Returns PR_TRUE if RZ_HasMMX() is true AND pref gfx.mmx.enabled is true. */
NS_GFX_(PRBool) RZ_IsMMXEnabled(void);

/* Returns PR_TRUE if pref gfx.win32.scratch_dib.enabled is true. */
NS_GFX_(PRBool) RZ_IsScratchDIBEnabled(void);

/* Forces re-reading cached optimization prefs on next query. */
NS_GFX_(void) RZ_RefreshPerfPrefs(void);

#ifdef __cplusplus
}
#endif

#endif /* nsCPUDetect_h___ */
