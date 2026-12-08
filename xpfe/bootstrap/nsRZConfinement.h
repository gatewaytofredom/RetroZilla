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
 * The Original Code is RetroZilla progressive OS confinement.
 *
 * Contributor(s):
 *   RetroZilla Contributors
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef nsRZConfinement_h___
#define nsRZConfinement_h___

#include "nscore.h"

/**
 * Early process confinement before XPCOM / GRE startup.
 * On Windows XP SP1+, calls SetDllDirectoryA("") via RZ_GetOsProcTable()
 * to mitigate current-working-directory DLL hijacking, unless disabled via
 * --no-sandbox or RZ_DISABLE_CONFINEMENT=1.
 */
void RZ_InitEarlyConfinement(int aArgc, char **aArgv);

/**
 * Apply progressive OS-level confinement after profile/prefs initialization
 * and before loading untrusted content:
 *  - Windows: SetProcessDEPPolicy, HeapSetInformation, SetDllDirectoryA, and
 *    optional level 2 Job Object / CreateRestrictedToken (gated by
 *    RZ_GetOsCaps() / RZ_GetOsProcTable() and security.sandbox.win32.level).
 *  - Linux: PR_SET_NO_NEW_PRIVS, Landlock ABI v1+ filesystem allowlist
 *    (security.sandbox.linux.landlock), and optional seccomp-bpf syscall
 *    deny-list (security.sandbox.linux.seccomp).
 */
void RZ_ApplyConfinement(int aArgc, char **aArgv);

#endif /* nsRZConfinement_h___ */
