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
 * The Original Code is RetroZilla Win32 widget performance helpers.
 *
 * Contributor(s):
 *   RetroZilla Contributors
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the GPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#include "nsWindowPerfWin.h"
#include "nsRZOsCaps.h"
#include "nsHardwareCaps.h"
#include "rz_os_caps.h"
#include "nsDebug.h"

/* Defaults mirror widget prefs:
 * - memory.trim_on_idle: true (2 = uninitialized, 1 = on, 0 = off)
 * - gfx.win32.scroll_coalesce.enabled: true
 */
static int gTrimOnIdle = 2;
static int gScrollCoalesce = 1;
static PRBool gIdleTrimPending = PR_FALSE;

#ifdef XP_WIN
static DWORD gLastUserActivityTick = 0;
static DWORD gLastTrimTick = 0;
#endif

static PRUint32
RZ_WinPerf_GetIdleTrimIntervalMs(void)
{
  const RZResourceProfile *profile = RZ_GetResourceProfile();
  if (profile) {
    return (PRUint32)(profile->ws_trim_idle_sec * 1000u);
  }
  return 10000u;
}

void
RZ_WinPerf_ConfigurePrefs(PRBool aHasTrimOnIdlePref, PRBool aTrimOnIdle,
                          PRBool aHasScrollCoalescePref, PRBool aScrollCoalesce)
{
  if (aHasTrimOnIdlePref) {
    gTrimOnIdle = aTrimOnIdle ? 1 : 0;
  } else {
    gTrimOnIdle = 1;
  }

  if (aHasScrollCoalescePref) {
    gScrollCoalesce = aScrollCoalesce ? 1 : 0;
  }
  if (RZ_IsRDPOptimizeEnabled()) {
    gScrollCoalesce = 1;
  }
}

void
RZ_WinPerf_NoteUserActivity(void)
{
#ifdef XP_WIN
  gLastUserActivityTick = ::GetTickCount();
  gIdleTrimPending = PR_TRUE;
#endif
}

PRBool
RZ_WinPerf_HasPendingIdleTrim(void)
{
  if (gTrimOnIdle == 0 || !gIdleTrimPending) {
    return PR_FALSE;
  }
  if (!RZ_HasOsApi(RZ_OS_API_WS_TRIM)) {
    return PR_FALSE;
  }
  if (RZ_WinPerf_GetIdleTrimIntervalMs() == 0u) {
    return PR_FALSE;
  }
  return PR_TRUE;
}

void
RZ_WinPerf_MaybeTrimWorkingSet(PRBool aOnClose)
{
#ifdef XP_WIN
  DWORD now;
  DWORD idleMs;
  DWORD minTrimGapMs;

  if (gTrimOnIdle == 0 || !RZ_HasOsApi(RZ_OS_API_WS_TRIM)) {
    gIdleTrimPending = PR_FALSE;
    return;
  }

  now = ::GetTickCount();
  idleMs = (DWORD)RZ_WinPerf_GetIdleTrimIntervalMs();

  if (!aOnClose) {
    if (idleMs == 0) {
      gIdleTrimPending = PR_FALSE;
      return;
    }
    if (!gIdleTrimPending) {
      return;
    }
    if (gLastUserActivityTick != 0 &&
        (now - gLastUserActivityTick) < idleMs) {
      return;
    }
  }

  minTrimGapMs = (idleMs > 0) ? idleMs : 10000u;
  if (gLastTrimTick != 0 && (now - gLastTrimTick) < minTrimGapMs) {
    if (!aOnClose) {
      gIdleTrimPending = PR_FALSE;
    }
    return;
  }

  RZ_TrimProcessWorkingSet();
  gLastTrimTick = now;
  gIdleTrimPending = PR_FALSE;
#else
  (void)aOnClose;
#endif
}

PRBool
RZ_WinPerf_HasQueuedScrollInput(void)
{
#ifdef XP_WIN
  MSG peekMsg;

  if (!gScrollCoalesce) {
    return PR_FALSE;
  }
  if (::PeekMessage(&peekMsg, NULL, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_NOREMOVE) &&
      (peekMsg.wParam & MK_LBUTTON)) {
    return PR_TRUE;
  }
  if (::PeekMessage(&peekMsg, NULL, WM_MOUSEWHEEL, WM_MOUSEWHEEL, PM_NOREMOVE)) {
    return PR_TRUE;
  }
#endif
  return PR_FALSE;
}

#ifdef XP_WIN
PRBool
RZ_WinPerf_ShouldFullInvalidateOnScroll(HWND aWnd,
                                        PRInt32 aDx,
                                        PRInt32 aDy,
                                        PRBool aHasClipRect)
{
  RECT clientRect;

  if (!gScrollCoalesce || aHasClipRect || !aWnd) {
    return PR_FALSE;
  }
  if (::GetClientRect(aWnd, &clientRect)) {
    PRInt32 cw = clientRect.right - clientRect.left;
    PRInt32 ch = clientRect.bottom - clientRect.top;
    if ((ch > 0 && PR_ABS(aDy) >= ch) || (cw > 0 && PR_ABS(aDx) >= cw)) {
      return PR_TRUE;
    }
  }
  return PR_FALSE;
}

PRBool
RZ_WinPerf_CoalesceDragMouseMove(HWND aWnd,
                                 WPARAM aWParam,
                                 LPARAM *aInOutLParam,
                                 POINT *aOutPoint)
{
  PRBool coalesced = PR_FALSE;
  MSG nextMsg;

  if (!gScrollCoalesce || !(aWParam & MK_LBUTTON) || !aWnd ||
      !aInOutLParam || !aOutPoint) {
    return PR_FALSE;
  }

  while (::PeekMessage(&nextMsg, aWnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_NOREMOVE) &&
         nextMsg.wParam == aWParam) {
    ::PeekMessage(&nextMsg, aWnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE);
    *aInOutLParam = nextMsg.lParam;
    *aOutPoint = nextMsg.pt;
    coalesced = PR_TRUE;
  }
  return coalesced;
}

PRBool
RZ_WinPerf_IsAlphaTranslucencySupported(void)
{
  if (!RZ_HasOsApi(RZ_OS_API_LAYERED_WINDOW)) {
    return PR_FALSE;
  }
  {
    const RZOsProcTable *procs = RZ_GetOsProcTable();
    return (procs && procs->pUpdateLayeredWindow) ? PR_TRUE : PR_FALSE;
  }
}

PRBool
RZ_WinPerf_UpdateLayeredWindow(HWND aWnd,
                               HDC aHdcDst,
                               POINT *aPptDst,
                               SIZE *aPsize,
                               HDC aHdcSrc,
                               POINT *aPptSrc,
                               COLORREF aCrKey,
                               void *aPblend,
                               DWORD aDwFlags)
{
  const RZOsProcTable *procs;

  if (!RZ_HasOsApi(RZ_OS_API_LAYERED_WINDOW)) {
    return PR_FALSE;
  }
  procs = RZ_GetOsProcTable();
  if (!procs || !procs->pUpdateLayeredWindow) {
    return PR_FALSE;
  }
  return procs->pUpdateLayeredWindow(aWnd, aHdcDst, aPptDst, aPsize,
                                     aHdcSrc, aPptSrc, aCrKey,
                                     aPblend, aDwFlags)
           ? PR_TRUE : PR_FALSE;
}
#endif /* XP_WIN */

PRBool
RZ_WinPerf_IsCursorTranslucencySupported(void)
{
  return (RZ_GetOsTier() >= RZ_OS_TIER_WINXP) ? PR_TRUE : PR_FALSE;
}

PRBool
RZ_WinPerf_IsWin2k(void)
{
  return (RZ_GetOsTier() == RZ_OS_TIER_WIN2K) ? PR_TRUE : PR_FALSE;
}

PRBool
RZ_WinPerf_IsWin95(void)
{
  return (RZ_GetOsTier() == RZ_OS_TIER_WIN95) ? PR_TRUE : PR_FALSE;
}

PRBool
RZ_WinPerf_IsOsMajorAtLeast4(void)
{
  const RZOsCaps *caps = RZ_GetOsCaps();
  return (caps && caps->major_version >= 4u) ? PR_TRUE : PR_FALSE;
}
