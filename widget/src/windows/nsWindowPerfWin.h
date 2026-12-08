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
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

#ifndef nsWindowPerfWin_h___
#define nsWindowPerfWin_h___

#include "prtypes.h"

#ifdef XP_WIN
#include <windows.h>
#endif

/**
 * Configure idle working-set trim and scroll/drag coalescing flags from
 * widget prefs. Safe to call multiple times; RDP optimization overrides
 * scroll coalescing to enabled.
 */
void RZ_WinPerf_ConfigurePrefs(PRBool aHasTrimOnIdlePref, PRBool aTrimOnIdle,
                               PRBool aHasScrollCoalescePref, PRBool aScrollCoalesce);

/**
 * Record the latest real user input or paint tick for idle working-set
 * trimming.
 */
void RZ_WinPerf_NoteUserActivity(void);

/**
 * Returns PR_TRUE if an idle working-set trim is pending and enabled by
 * prefs and the active RZResourceProfile.
 */
PRBool RZ_WinPerf_HasPendingIdleTrim(void);

/**
 * Trim the process working set via centralized RZ_TrimProcessWorkingSet()
 * if enabled and the RZResourceProfile idle interval (or close trigger)
 * has elapsed.
 */
void RZ_WinPerf_MaybeTrimWorkingSet(PRBool aOnClose);

/**
 * Returns PR_TRUE if scroll/drag coalescing is enabled and queued
 * WM_MOUSEMOVE (with MK_LBUTTON) or WM_MOUSEWHEEL input is pending.
 */
PRBool RZ_WinPerf_HasQueuedScrollInput(void);

#ifdef XP_WIN
/**
 * Returns PR_TRUE if a full client-area invalidate should replace
 * ScrollWindowEx when scrolling by (aDx, aDy) >= client dimensions.
 */
PRBool RZ_WinPerf_ShouldFullInvalidateOnScroll(HWND aWnd,
                                               PRInt32 aDx,
                                               PRInt32 aDy,
                                               PRBool aHasClipRect);

/**
 * Coalesce consecutive queued WM_MOUSEMOVE messages matching aWParam while
 * dragging (MK_LBUTTON). Updates *aInOutLParam and *aOutPoint when
 * coalesced; returns PR_TRUE if at least one message was coalesced.
 */
PRBool RZ_WinPerf_CoalesceDragMouseMove(HWND aWnd,
                                        WPARAM aWParam,
                                        LPARAM *aInOutLParam,
                                        POINT *aOutPoint);

/**
 * Layered-window alpha translucency support via centralized RZ_OS_API_LAYERED_WINDOW.
 */
PRBool RZ_WinPerf_IsAlphaTranslucencySupported(void);
PRBool RZ_WinPerf_UpdateLayeredWindow(HWND aWnd,
                                      HDC aHdcDst,
                                      POINT *aPptDst,
                                      SIZE *aPsize,
                                      HDC aHdcSrc,
                                      POINT *aPptSrc,
                                      COLORREF aCrKey,
                                      void *aPblend,
                                      DWORD aDwFlags);
#endif /* XP_WIN */

/**
 * Centralized OS tier helpers replacing inline GetVersionEx probes.
 */
PRBool RZ_WinPerf_IsCursorTranslucencySupported(void);
PRBool RZ_WinPerf_IsWin2k(void);
PRBool RZ_WinPerf_IsWin95(void);
PRBool RZ_WinPerf_IsOsMajorAtLeast4(void);

#endif /* nsWindowPerfWin_h___ */
