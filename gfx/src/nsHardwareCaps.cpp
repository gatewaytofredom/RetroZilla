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

#include "nsHardwareCaps.h"
#include "nsCOMPtr.h"
#include "nsIPrefService.h"
#include "nsIPrefBranch.h"
#include "nsServiceManagerUtils.h"
#include "nsCRT.h"
#include "prsystem.h"

#ifdef XP_WIN
#include <windows.h>
#endif

/* Tri-state pref values:
 * -1 = uninitialized, 0 = auto, 1 = forced false, 2 = forced true */
enum {
  RZ_TRI_UNINIT = -1,
  RZ_TRI_AUTO   = 0,
  RZ_TRI_FALSE  = 1,
  RZ_TRI_TRUE   = 2
};

/* Cached hardware probe state */
static PRInt32  gBasicProbed = 0;
static PRUint32 gPhysMemMB = 0;
static PRUint32 gDisplayBPP = 0;
static PRInt32  gIsRemoteSession = 0;

static PRInt32  gDDrawProbed = 0;
static PRInt32  gHasYUVOverlay = 0;
static PRUint32 gYUVFourCCMask = 0;

static PRInt32  gDSoundProbed = 0;
static PRInt32  gHasHwAudioDSP = 0;

static PRInt32  gOpenGLProbed = 0;
static PRInt32  gHasHwOpenGL = 0;
static PRUint32 gGPUQuirks = RZ_GPU_QUIRK_NONE;

/* Cached tri-state prefs */
static PRInt32 gPrefLowRAM = RZ_TRI_UNINIT;
static PRInt32 gPrefRDPOptimize = RZ_TRI_UNINIT;
static PRInt32 gPrefFastJPEGDCT = RZ_TRI_UNINIT;
static PRInt32 gPrefYUVOverlay = RZ_TRI_UNINIT;
static PRInt32 gPrefHwAudioDSP = RZ_TRI_UNINIT;
static PRInt32 gPrefOpenGLAccel = RZ_TRI_UNINIT;

static PRInt32
RZ_ReadTriStatePref(nsIPrefBranch* aBranch, const char* aPrefName)
{
  char* val = nsnull;
  PRInt32 result = RZ_TRI_AUTO;
  if (!aBranch) {
    return RZ_TRI_AUTO;
  }
  if (NS_SUCCEEDED(aBranch->GetCharPref(aPrefName, &val)) && val) {
    if (nsCRT::strcasecmp(val, "true") == 0 ||
        nsCRT::strcmp(val, "1") == 0 ||
        nsCRT::strcasecmp(val, "on") == 0) {
      result = RZ_TRI_TRUE;
    } else if (nsCRT::strcasecmp(val, "false") == 0 ||
               nsCRT::strcmp(val, "0") == 0 ||
               nsCRT::strcasecmp(val, "off") == 0) {
      result = RZ_TRI_FALSE;
    } else {
      result = RZ_TRI_AUTO;
    }
    nsCRT::free(val);
  }
  return result;
}

static void
RZ_LoadHardwarePrefs(void)
{
  nsCOMPtr<nsIPrefService> prefs(do_GetService(NS_PREFSERVICE_CONTRACTID));
  if (!prefs) {
    return;
  }
  nsCOMPtr<nsIPrefBranch> branch;
  if (NS_FAILED(prefs->GetBranch(nsnull, getter_AddRefs(branch))) || !branch) {
    return;
  }

  gPrefLowRAM = RZ_ReadTriStatePref(branch, "memory.low_ram_mode");
  gPrefRDPOptimize = RZ_ReadTriStatePref(branch, "gfx.rdp.optimize");
  gPrefFastJPEGDCT = RZ_ReadTriStatePref(branch, "image.jpeg.fast_dct");
  gPrefYUVOverlay = RZ_ReadTriStatePref(branch, "gfx.ddraw.yuv_overlay");
  gPrefHwAudioDSP = RZ_ReadTriStatePref(branch, "media.dsound.hardware_dsp");
  gPrefOpenGLAccel = RZ_ReadTriStatePref(branch, "gfx.opengl.accel");
}

static PRBool
RZ_ResolveTriState(PRInt32 aPrefVal, PRBool aAutoVal)
{
  if (aPrefVal == RZ_TRI_TRUE) {
    return PR_TRUE;
  }
  if (aPrefVal == RZ_TRI_FALSE) {
    return PR_FALSE;
  }
  return aAutoVal;
}

static void
RZ_ProbeBasicHardware(void)
{
  if (gBasicProbed) {
    return;
  }
  gBasicProbed = 1;

#ifdef XP_WIN
  {
    /* GlobalMemoryStatus is Win95+ standard in kernel32.dll. */
    MEMORYSTATUS ms;
    ms.dwLength = sizeof(ms);
    ::GlobalMemoryStatus(&ms);
    if (ms.dwTotalPhys > 0) {
      /* Round to nearest MB so 127.5 MB reports 128 MB, 191.5 MB reports 192 MB. */
      gPhysMemMB = (PRUint32)((ms.dwTotalPhys + (512u * 1024u)) / (1024u * 1024u));
    }
  }

  /* Dynamically resolve user32/gdi32 so gkgfx.dll gains zero link dependencies. */
  {
    typedef int (WINAPI *GetSystemMetricsFn)(int);
    typedef HDC (WINAPI *GetDCFn)(HWND);
    typedef int (WINAPI *ReleaseDCFn)(HWND, HDC);
    typedef int (WINAPI *GetDeviceCapsFn)(HDC, int);

    HMODULE hUser32 = ::GetModuleHandleA("user32.dll");
    if (!hUser32) {
      hUser32 = ::LoadLibraryA("user32.dll");
    }
    if (hUser32) {
      GetSystemMetricsFn pGetSystemMetrics =
        (GetSystemMetricsFn)::GetProcAddress(hUser32, "GetSystemMetrics");
      if (pGetSystemMetrics) {
        /* SM_REMOTESESSION == 0x1000; safely returns 0 on Win95/98/ME/NT4. */
        gIsRemoteSession = pGetSystemMetrics(0x1000) ? 1 : 0;
      }

      GetDCFn pGetDC = (GetDCFn)::GetProcAddress(hUser32, "GetDC");
      ReleaseDCFn pReleaseDC = (ReleaseDCFn)::GetProcAddress(hUser32, "ReleaseDC");
      HMODULE hGdi32 = ::GetModuleHandleA("gdi32.dll");
      if (!hGdi32) {
        hGdi32 = ::LoadLibraryA("gdi32.dll");
      }
      if (pGetDC && pReleaseDC && hGdi32) {
        GetDeviceCapsFn pGetDeviceCaps =
          (GetDeviceCapsFn)::GetProcAddress(hGdi32, "GetDeviceCaps");
        if (pGetDeviceCaps) {
          HDC hdc = pGetDC(NULL);
          if (hdc) {
            /* BITSPIXEL == 12 */
            int bpp = pGetDeviceCaps(hdc, 12);
            if (bpp > 0) {
              gDisplayBPP = (PRUint32)bpp;
            }
            pReleaseDC(NULL, hdc);
          }
        }
      }
    }
  }
#else
  {
    PRUint64 bytes = PR_GetPhysicalMemorySize();
    if (LL_CMP(bytes, >, LL_ZERO)) {
      PRUint64 mb;
      LL_SHR(mb, bytes, 20);
      LL_L2UI(gPhysMemMB, mb);
    }
  }
#endif
}

#ifdef XP_WIN

/* Minimal ABI-exact COM helpers (zero DirectX SDK header dependency, VC6 safe). */
typedef HRESULT (WINAPI *RZ_DirectDrawCreateFn)(void*, void**, void*);
typedef ULONG   (WINAPI *RZ_ComReleaseFn)(void*);
typedef HRESULT (WINAPI *RZ_DDGetCapsFn)(void*, void*, void*);
typedef HRESULT (WINAPI *RZ_DDGetFourCCFn)(void*, DWORD*, DWORD*);

typedef HRESULT (WINAPI *RZ_DirectSoundCreateFn)(void*, void**, void*);
typedef HRESULT (WINAPI *RZ_DSGetCapsFn)(void*, void*);

static void
RZ_ProbeDirectDraw(void)
{
  if (gDDrawProbed) {
    return;
  }
  gDDrawProbed = 1;
  gHasYUVOverlay = 0;
  gYUVFourCCMask = 0;

  RZ_ProbeBasicHardware();
  if (gIsRemoteSession) {
    /* RDPDD.dll has no hardware DirectDraw overlay. */
    return;
  }

  HMODULE hDDraw = ::LoadLibraryA("ddraw.dll");
  if (!hDDraw) {
    return;
  }

  RZ_DirectDrawCreateFn pDirectDrawCreate =
    (RZ_DirectDrawCreateFn)::GetProcAddress(hDDraw, "DirectDrawCreate");
  if (pDirectDrawCreate) {
    void* pDD = NULL;
    if (SUCCEEDED(pDirectDrawCreate(NULL, &pDD, NULL)) && pDD) {
      void** vtbl = *(void***)pDD;
      /* IDirectDraw vtable: 2=Release, 11=GetCaps, 13=GetFourCCCodes */
      RZ_ComReleaseFn pRelease = (RZ_ComReleaseFn)vtbl[2];
      RZ_DDGetCapsFn pGetCaps = (RZ_DDGetCapsFn)vtbl[11];
      RZ_DDGetFourCCFn pGetFourCC = (RZ_DDGetFourCCFn)vtbl[13];

      /* DDCAPS: dwSize at [0], dwCaps at [1] across DX1 (172B), DX3 (316B), DX7 (380B). */
      DWORD halCaps[128];
      DWORD helCaps[128];
      static const DWORD kSizes[3] = { 380, 316, 172 };
      HRESULT hr = E_FAIL;
      PRInt32 i;
      for (i = 0; i < 3; ++i) {
        memset(halCaps, 0, sizeof(halCaps));
        memset(helCaps, 0, sizeof(helCaps));
        halCaps[0] = kSizes[i];
        helCaps[0] = kSizes[i];
        hr = pGetCaps(pDD, halCaps, helCaps);
        if (SUCCEEDED(hr)) {
          break;
        }
      }

      /* DDCAPS_OVERLAY == 0x00000800 */
      if (SUCCEEDED(hr) && (halCaps[1] & 0x00000800u)) {
        gHasYUVOverlay = 1;

        DWORD numCodes = 0;
        if (SUCCEEDED(pGetFourCC(pDD, &numCodes, NULL)) && numCodes > 0) {
          if (numCodes > 64) {
            numCodes = 64;
          }
          DWORD codes[64];
          memset(codes, 0, sizeof(codes));
          if (SUCCEEDED(pGetFourCC(pDD, &numCodes, codes))) {
            DWORD j;
            for (j = 0; j < numCodes; ++j) {
              /* Little-endian FourCCs: 'YUY2', 'UYVY', 'YV12' */
              if (codes[j] == 0x32595559u) {
                gYUVFourCCMask |= RZ_FOURCC_YUY2;
              } else if (codes[j] == 0x59565955u) {
                gYUVFourCCMask |= RZ_FOURCC_UYVY;
              } else if (codes[j] == 0x32315659u) {
                gYUVFourCCMask |= RZ_FOURCC_YV12;
              }
            }
          }
        }
      }

      pRelease(pDD);
    }
  }

  ::FreeLibrary(hDDraw);
}

static void
RZ_ProbeDirectSound(void)
{
  if (gDSoundProbed) {
    return;
  }
  gDSoundProbed = 1;
  gHasHwAudioDSP = 0;

  RZ_ProbeBasicHardware();
  if (gIsRemoteSession) {
    return;
  }

  HMODULE hDSound = ::LoadLibraryA("dsound.dll");
  if (!hDSound) {
    return;
  }

  RZ_DirectSoundCreateFn pDirectSoundCreate =
    (RZ_DirectSoundCreateFn)::GetProcAddress(hDSound, "DirectSoundCreate");
  if (pDirectSoundCreate) {
    void* pDS = NULL;
    if (SUCCEEDED(pDirectSoundCreate(NULL, &pDS, NULL)) && pDS) {
      void** vtbl = *(void***)pDS;
      /* IDirectSound vtable: 2=Release, 4=GetCaps */
      RZ_ComReleaseFn pRelease = (RZ_ComReleaseFn)vtbl[2];
      RZ_DSGetCapsFn pGetCaps = (RZ_DSGetCapsFn)vtbl[4];

      /* DSCAPS is 24 DWORDs (96 bytes):
       * [0]=dwSize, [5]=dwMaxHwMixingAllBuffers, [8]=dwFreeHwMixingAllBuffers */
      DWORD dsCaps[24];
      memset(dsCaps, 0, sizeof(dsCaps));
      dsCaps[0] = sizeof(dsCaps);
      if (SUCCEEDED(pGetCaps(pDS, dsCaps))) {
        if (dsCaps[5] > 0 || dsCaps[8] > 0) {
          gHasHwAudioDSP = 1;
        }
      }

      pRelease(pDS);
    }
  }

  ::FreeLibrary(hDSound);
}

static PRBool
RZ_ContainsCaseInsensitive(const char* aHaystack, const char* aNeedle)
{
  if (!aHaystack || !aNeedle || !*aNeedle) {
    return PR_FALSE;
  }
  PRUint32 needleLen = nsCRT::strlen(aNeedle);
  const char* p = aHaystack;
  while (*p) {
    if (nsCRT::strncasecmp(p, aNeedle, needleLen) == 0) {
      return PR_TRUE;
    }
    ++p;
  }
  return PR_FALSE;
}

static void
RZ_ProbeOpenGL(void)
{
  if (gOpenGLProbed) {
    return;
  }
  gOpenGLProbed = 1;
  gHasHwOpenGL = 0;
  gGPUQuirks = RZ_GPU_QUIRK_NONE;

  RZ_ProbeBasicHardware();
  if (gIsRemoteSession) {
    return;
  }

  HMODULE hUser32 = ::LoadLibraryA("user32.dll");
  HMODULE hGdi32 = ::LoadLibraryA("gdi32.dll");
  HMODULE hGL = ::LoadLibraryA("opengl32.dll");
  if (!hUser32 || !hGdi32 || !hGL) {
    if (hGL) ::FreeLibrary(hGL);
    if (hGdi32) ::FreeLibrary(hGdi32);
    if (hUser32) ::FreeLibrary(hUser32);
    return;
  }

  typedef HWND (WINAPI *CreateWindowExAFn)(DWORD, LPCSTR, LPCSTR, DWORD,
                                           int, int, int, int, HWND, HMENU,
                                           HINSTANCE, LPVOID);
  typedef BOOL (WINAPI *DestroyWindowFn)(HWND);
  typedef HDC  (WINAPI *GetDCFn)(HWND);
  typedef int  (WINAPI *ReleaseDCFn)(HWND, HDC);
  typedef int  (WINAPI *ChoosePixelFormatFn)(HDC, const PIXELFORMATDESCRIPTOR*);
  typedef BOOL (WINAPI *SetPixelFormatFn)(HDC, int, const PIXELFORMATDESCRIPTOR*);
  typedef HGLRC (WINAPI *wglCreateContextFn)(HDC);
  typedef BOOL  (WINAPI *wglMakeCurrentFn)(HDC, HGLRC);
  typedef BOOL  (WINAPI *wglDeleteContextFn)(HGLRC);
  typedef const unsigned char* (WINAPI *glGetStringFn)(unsigned int);

  CreateWindowExAFn pCreateWindowExA =
    (CreateWindowExAFn)::GetProcAddress(hUser32, "CreateWindowExA");
  DestroyWindowFn pDestroyWindow =
    (DestroyWindowFn)::GetProcAddress(hUser32, "DestroyWindow");
  GetDCFn pGetDC = (GetDCFn)::GetProcAddress(hUser32, "GetDC");
  ReleaseDCFn pReleaseDC = (ReleaseDCFn)::GetProcAddress(hUser32, "ReleaseDC");
  ChoosePixelFormatFn pChoosePixelFormat =
    (ChoosePixelFormatFn)::GetProcAddress(hGdi32, "ChoosePixelFormat");
  SetPixelFormatFn pSetPixelFormat =
    (SetPixelFormatFn)::GetProcAddress(hGdi32, "SetPixelFormat");
  wglCreateContextFn pWglCreateContext =
    (wglCreateContextFn)::GetProcAddress(hGL, "wglCreateContext");
  wglMakeCurrentFn pWglMakeCurrent =
    (wglMakeCurrentFn)::GetProcAddress(hGL, "wglMakeCurrent");
  wglDeleteContextFn pWglDeleteContext =
    (wglDeleteContextFn)::GetProcAddress(hGL, "wglDeleteContext");
  glGetStringFn pGlGetString =
    (glGetStringFn)::GetProcAddress(hGL, "glGetString");

  if (pCreateWindowExA && pDestroyWindow && pGetDC && pReleaseDC &&
      pChoosePixelFormat && pSetPixelFormat && pWglCreateContext &&
      pWglMakeCurrent && pWglDeleteContext && pGlGetString) {
    HWND hwnd = pCreateWindowExA(0, "STATIC", "", 0, 0, 0, 16, 16,
                                 NULL, NULL, NULL, NULL);
    if (hwnd) {
      HDC hdc = pGetDC(hwnd);
      if (hdc) {
        PIXELFORMATDESCRIPTOR pfd;
        memset(&pfd, 0, sizeof(pfd));
        pfd.nSize = sizeof(pfd);
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = (BYTE)(gDisplayBPP > 0 ? gDisplayBPP : 16);
        pfd.cDepthBits = 16;
        pfd.iLayerType = PFD_MAIN_PLANE;

        int pf = pChoosePixelFormat(hdc, &pfd);
        if (pf > 0 && pSetPixelFormat(hdc, pf, &pfd)) {
          HGLRC hglrc = pWglCreateContext(hdc);
          if (hglrc) {
            if (pWglMakeCurrent(hdc, hglrc)) {
              /* GL_RENDERER == 0x1F01 */
              const char* renderer = (const char*)pGlGetString(0x1F01u);
              if (renderer && !RZ_ContainsCaseInsensitive(renderer, "GDI Generic")) {
                gHasHwOpenGL = 1;
                gGPUQuirks |= RZ_GPU_QUIRK_NO_NPOT;
                if (RZ_ContainsCaseInsensitive(renderer, "Rage")) {
                  gGPUQuirks |= RZ_GPU_QUIRK_NO_FOG | RZ_GPU_QUIRK_PREFER_RGB5;
                } else if (gDisplayBPP > 0 && gDisplayBPP <= 16) {
                  gGPUQuirks |= RZ_GPU_QUIRK_PREFER_RGB5;
                }
              }
              pWglMakeCurrent(NULL, NULL);
            }
            pWglDeleteContext(hglrc);
          }
        }
        pReleaseDC(hwnd, hdc);
      }
      pDestroyWindow(hwnd);
    }
  }

  ::FreeLibrary(hGL);
  ::FreeLibrary(hGdi32);
  ::FreeLibrary(hUser32);
}

#endif /* XP_WIN */

extern "C" NS_GFX_(PRUint32)
RZ_GetPhysicalMemoryMB(void)
{
  RZ_ProbeBasicHardware();
  return gPhysMemMB;
}

extern "C" NS_GFX_(PRUint32)
RZ_GetDisplayBPP(void)
{
  RZ_ProbeBasicHardware();
  return gDisplayBPP;
}

extern "C" NS_GFX_(PRBool)
RZ_IsLowColorDisplay(void)
{
  RZ_ProbeBasicHardware();
  return (gDisplayBPP > 0 && gDisplayBPP <= 16) ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_IsRemoteSession(void)
{
  RZ_ProbeBasicHardware();
  return gIsRemoteSession ? PR_TRUE : PR_FALSE;
}

extern "C" NS_GFX_(PRBool)
RZ_IsLowRAMMode(void)
{
  RZ_ProbeBasicHardware();
  if (gPrefLowRAM == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  PRBool autoVal = (gPhysMemMB > 0 && gPhysMemMB <= RZ_LOW_RAM_THRESHOLD_MB)
                     ? PR_TRUE : PR_FALSE;
  return RZ_ResolveTriState(gPrefLowRAM, autoVal);
}

extern "C" NS_GFX_(PRBool)
RZ_IsRDPOptimizeEnabled(void)
{
  RZ_ProbeBasicHardware();
  if (gPrefRDPOptimize == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  return RZ_ResolveTriState(gPrefRDPOptimize,
                            gIsRemoteSession ? PR_TRUE : PR_FALSE);
}

extern "C" NS_GFX_(PRBool)
RZ_UseFastJPEGDCT(void)
{
  RZ_ProbeBasicHardware();
  if (gPrefFastJPEGDCT == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  PRBool autoVal = (RZ_IsLowRAMMode() || RZ_IsLowColorDisplay())
                     ? PR_TRUE : PR_FALSE;
  return RZ_ResolveTriState(gPrefFastJPEGDCT, autoVal);
}

extern "C" NS_GFX_(PRBool)
RZ_HasHardwareYUVOverlay(void)
{
  if (gPrefYUVOverlay == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  if (gPrefYUVOverlay == RZ_TRI_FALSE) {
    return PR_FALSE;
  }
#ifdef XP_WIN
  RZ_ProbeDirectDraw();
  if (gPrefYUVOverlay == RZ_TRI_TRUE) {
    return PR_TRUE;
  }
  return gHasYUVOverlay ? PR_TRUE : PR_FALSE;
#else
  return (gPrefYUVOverlay == RZ_TRI_TRUE) ? PR_TRUE : PR_FALSE;
#endif
}

extern "C" NS_GFX_(PRUint32)
RZ_GetYUVOverlayFourCCMask(void)
{
#ifdef XP_WIN
  RZ_ProbeDirectDraw();
  return gYUVFourCCMask;
#else
  return 0u;
#endif
}

extern "C" NS_GFX_(PRBool)
RZ_HasHardwareAudioDSP(void)
{
  if (gPrefHwAudioDSP == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  if (gPrefHwAudioDSP == RZ_TRI_FALSE) {
    return PR_FALSE;
  }
#ifdef XP_WIN
  RZ_ProbeDirectSound();
  if (gPrefHwAudioDSP == RZ_TRI_TRUE) {
    return PR_TRUE;
  }
  return gHasHwAudioDSP ? PR_TRUE : PR_FALSE;
#else
  return (gPrefHwAudioDSP == RZ_TRI_TRUE) ? PR_TRUE : PR_FALSE;
#endif
}

extern "C" NS_GFX_(PRBool)
RZ_HasHardwareOpenGL(void)
{
  if (gPrefOpenGLAccel == RZ_TRI_UNINIT) {
    RZ_LoadHardwarePrefs();
  }
  if (gPrefOpenGLAccel == RZ_TRI_FALSE) {
    return PR_FALSE;
  }
#ifdef XP_WIN
  RZ_ProbeOpenGL();
  if (gPrefOpenGLAccel == RZ_TRI_TRUE) {
    return PR_TRUE;
  }
  return gHasHwOpenGL ? PR_TRUE : PR_FALSE;
#else
  return (gPrefOpenGLAccel == RZ_TRI_TRUE) ? PR_TRUE : PR_FALSE;
#endif
}

extern "C" NS_GFX_(PRUint32)
RZ_GetGPUQuirks(void)
{
#ifdef XP_WIN
  RZ_ProbeOpenGL();
  return gGPUQuirks;
#else
  return RZ_GPU_QUIRK_NONE;
#endif
}

extern "C" NS_GFX_(void)
RZ_RefreshHardwareCapsPrefs(void)
{
  gPrefLowRAM = RZ_TRI_UNINIT;
  gPrefRDPOptimize = RZ_TRI_UNINIT;
  gPrefFastJPEGDCT = RZ_TRI_UNINIT;
  gPrefYUVOverlay = RZ_TRI_UNINIT;
  gPrefHwAudioDSP = RZ_TRI_UNINIT;
  gPrefOpenGLAccel = RZ_TRI_UNINIT;
}
