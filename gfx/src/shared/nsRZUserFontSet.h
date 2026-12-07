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
 * The Original Code is mozilla.org code.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2001
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *   RetroZilla team
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"),
 * or the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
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

/* RetroZilla (card 173): user font (@font-face) loading.
   Downloads the font file referenced by @font-face src: url(...), decodes
   WOFF1 containers with the bundled zlib, and registers the raw TTF/OTF
   data with the platform font system:
     - Linux/Xft: Fontconfig app font (FcConfigAppFontAddFile)
     - Win32:     AddFontMemResourceEx resolved via GetProcAddress
                  (Win2000+), falling back to temp-file AddFontResourceA
                  so the Windows 95 import floor is preserved.
   The implementation is header-only (static functions) so that both
   gfx/src/shared/nsRZUserFontSet.cpp and layout/style/nsCSSParser.cpp (which
   cannot link against gfxshared_s.a) can use it.  zlib entry points are
   resolved at runtime through NSPR (libmozz.so / MOZZ.DLL export the
   MOZ_Z_* symbols) to avoid any new link-time dependency. */

#ifndef nsRZUserFontSet_h__
#define nsRZUserFontSet_h__

#include "nspr.h"
#include "prlock.h"
#include "prlink.h"
#include "prprf.h"
#include "prmem.h"
#include "nsString.h"
#include "nsVoidArray.h"
#include "nsCOMPtr.h"
#include "nsNetUtil.h"
#include "nsIURI.h"
#include "nsIInputStream.h"
#include "nsReadableUtils.h"
#include "zlib/zlib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(XP_WIN)
#include <windows.h>
#endif

#if defined(XP_UNIX) && defined(MOZ_ENABLE_XFT)
#include <fontconfig/fontconfig.h>
#endif

/* ------------------------------------------------------------------ */
/* Big-endian helpers (WOFF and sfnt structures are big-endian)       */
/* ------------------------------------------------------------------ */

static PRUint32 RZReadBE32(const char* p)
{
  const unsigned char* u = (const unsigned char*)p;
  return ((PRUint32)u[0] << 24) | ((PRUint32)u[1] << 16) |
         ((PRUint32)u[2] << 8)  |  (PRUint32)u[3];
}

static PRUint16 RZReadBE16(const char* p)
{
  const unsigned char* u = (const unsigned char*)p;
  return (PRUint16)(((PRUint16)u[0] << 8) | (PRUint16)u[1]);
}

static void RZWriteBE32(char* p, PRUint32 v)
{
  unsigned char* u = (unsigned char*)p;
  u[0] = (unsigned char)(v >> 24);
  u[1] = (unsigned char)(v >> 16);
  u[2] = (unsigned char)(v >> 8);
  u[3] = (unsigned char)(v);
}

static void RZWriteBE16(char* p, PRUint16 v)
{
  unsigned char* u = (unsigned char*)p;
  u[0] = (unsigned char)(v >> 8);
  u[1] = (unsigned char)(v);
}

/* ------------------------------------------------------------------ */
/* Bundled zlib, resolved at runtime (MOZ_Z_* exports of mozz)        */
/* ------------------------------------------------------------------ */

typedef int (*RZInflateInitFn)(z_stream*, const char*, int);
typedef int (*RZInflateFn)(z_stream*, int);
typedef int (*RZInflateEndFn)(z_stream*);

static PRLibrary* RZLoadMozZ(PRFuncPtr* aInflateInit, PRFuncPtr* aInflate,
                             PRFuncPtr* aInflateEnd)
{
  static PRLibrary* lib = nsnull;
  static PRBool tried = PR_FALSE;
  if (!tried) {
    tried = PR_TRUE;
#if defined(XP_WIN)
    lib = PR_LoadLibrary("mozz");
#else
    lib = PR_LoadLibrary("libmozz.so");
#endif
  }
  if (!lib) {
    return nsnull;
  }
  *aInflateInit = PR_FindFunctionSymbol(lib, "MOZ_Z_inflateInit_");
  *aInflate = PR_FindFunctionSymbol(lib, "MOZ_Z_inflate");
  *aInflateEnd = PR_FindFunctionSymbol(lib, "MOZ_Z_inflateEnd");
  if (!*aInflateInit || !*aInflate || !*aInflateEnd) {
    return nsnull;
  }
  return lib;
}

/* ------------------------------------------------------------------ */
/* WOFF1 decoding (WOFF spec: zlib-compressed sfnt tables)            */
/* ------------------------------------------------------------------ */

#define RZ_WOFF_SIG 0x774F4646u /* "wOFF" */
#define RZ_SFNT_TTF 0x00010000u
#define RZ_SFNT_OTTO 0x4F54544Fu /* "OTTO" */

static PRBool RZIsRawSfnt(const char* aData, PRUint32 aLen)
{
  PRUint32 sig;
  if (aLen < 4) {
    return PR_FALSE;
  }
  sig = RZReadBE32(aData);
  return (sig == RZ_SFNT_TTF) || (sig == RZ_SFNT_OTTO) ||
         (sig == 0x74727565u) /* "true" */ || (sig == 0x74746366u) /* "ttcf" */;
}

static PRBool RZIsWOFF(const char* aData, PRUint32 aLen)
{
  return (aLen >= 4) && (RZReadBE32(aData) == RZ_WOFF_SIG);
}

/* Decompress one WOFF table with zlib into aDst (aOrigLen bytes). */
static PRBool RZInflateTable(const char* aSrc, PRUint32 aCompLen,
                             char* aDst, PRUint32 aOrigLen)
{
  PRFuncPtr fInit, fInflate, fEnd;
  RZInflateInitFn pfnInit;
  RZInflateFn pfnInflate;
  RZInflateEndFn pfnEnd;
  z_stream zs;
  int ret;
  PRBool ok;

  if (!RZLoadMozZ(&fInit, &fInflate, &fEnd)) {
    return PR_FALSE;
  }
  pfnInit = (RZInflateInitFn)fInit;
  pfnInflate = (RZInflateFn)fInflate;
  pfnEnd = (RZInflateEndFn)fEnd;

  memset(&zs, 0, sizeof(zs));
  if (pfnInit(&zs, ZLIB_VERSION, (int)sizeof(z_stream)) != Z_OK) {
    return PR_FALSE;
  }
  zs.next_in = (Bytef*)aSrc;
  zs.avail_in = aCompLen;
  zs.next_out = (Bytef*)aDst;
  zs.avail_out = aOrigLen;
  ret = pfnInflate(&zs, Z_FINISH);
  ok = (ret == Z_STREAM_END) && (zs.total_out == aOrigLen);
  pfnEnd(&zs);
  return ok;
}

/* Convert a WOFF1 font to a raw sfnt (TTF/OTF) in aOut. */
static PRBool RZDecodeWOFF(const char* aData, PRUint32 aLen, nsCString& aOut)
{
  PRUint32 flavor;
  PRUint32 numTables;
  PRUint32 dirEnd;
  PRUint32 i;
  PRUint32 j;
  PRUint32* tags = nsnull;
  PRUint32* offsets = nsnull;
  PRUint32* compLens = nsnull;
  PRUint32* origLens = nsnull;
  PRUint32* checksums = nsnull;
  char** tables = nsnull;
  PRUint32* order = nsnull;
  PRUint32 sfntSize;
  PRUint32 maxPow2;
  PRUint32 entrySelector;
  PRUint32 searchRange;
  PRUint32 rangeShift;
  PRUint32 curOffset;
  PRBool ok = PR_FALSE;
  char* out;

  if (aLen < 44) {
    return PR_FALSE;
  }
  flavor = RZReadBE32(aData + 4);
  numTables = RZReadBE16(aData + 12);
  dirEnd = 44 + numTables * 20;
  if (numTables == 0 || dirEnd > aLen) {
    return PR_FALSE;
  }

  tags = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  offsets = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  compLens = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  origLens = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  checksums = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  tables = (char**)PR_Malloc(numTables * sizeof(char*));
  order = (PRUint32*)PR_Malloc(numTables * sizeof(PRUint32));
  if (!tags || !offsets || !compLens || !origLens || !checksums || !tables || !order) {
    goto done;
  }
  for (i = 0; i < numTables; ++i) {
    tables[i] = nsnull;
  }

  sfntSize = 12 + numTables * 16;
  for (i = 0; i < numTables; ++i) {
    const char* e = aData + 44 + i * 20;
    tags[i] = RZReadBE32(e);
    offsets[i] = RZReadBE32(e + 4);
    compLens[i] = RZReadBE32(e + 8);
    origLens[i] = RZReadBE32(e + 12);
    checksums[i] = RZReadBE32(e + 16);
    order[i] = i;
    if ((PRUint64)offsets[i] + compLens[i] > aLen) {
      goto done;
    }
    sfntSize += (origLens[i] + 3) & ~3u;
  }

  /* Decompress each table. */
  for (i = 0; i < numTables; ++i) {
    tables[i] = (char*)PR_Malloc(origLens[i] ? origLens[i] : 1);
    if (!tables[i]) {
      goto done;
    }
    if (compLens[i] == origLens[i]) {
      memcpy(tables[i], aData + offsets[i], origLens[i]);
    } else if (!RZInflateTable(aData + offsets[i], compLens[i],
                               tables[i], origLens[i])) {
      goto done;
    }
  }

  /* Sort table indices by tag (sfnt directory must be tag-ordered). */
  for (i = 1; i < numTables; ++i) {
    PRUint32 key = order[i];
    PRUint32 keyTag = tags[key];
    j = i;
    while (j > 0 && tags[order[j - 1]] > keyTag) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = key;
  }

  /* sfnt header search fields. */
  maxPow2 = 1;
  entrySelector = 0;
  while ((maxPow2 << 1) <= numTables) {
    maxPow2 <<= 1;
    ++entrySelector;
  }
  searchRange = maxPow2 * 16;
  rangeShift = numTables * 16 - searchRange;

  aOut.SetLength(sfntSize);
  out = aOut.BeginWriting();
  if (!out) {
    goto done;
  }
  memset(out, 0, sfntSize);
  RZWriteBE32(out + 0, flavor);
  RZWriteBE16(out + 4, (PRUint16)numTables);
  RZWriteBE16(out + 6, (PRUint16)searchRange);
  RZWriteBE16(out + 8, (PRUint16)entrySelector);
  RZWriteBE16(out + 10, (PRUint16)rangeShift);

  curOffset = 12 + numTables * 16;
  for (i = 0; i < numTables; ++i) {
    PRUint32 idx = order[i];
    char* rec = out + 12 + i * 16;
    RZWriteBE32(rec + 0, tags[idx]);
    RZWriteBE32(rec + 4, checksums[idx]);
    RZWriteBE32(rec + 8, curOffset);
    RZWriteBE32(rec + 12, origLens[idx]);
    memcpy(out + curOffset, tables[idx], origLens[idx]);
    curOffset += (origLens[idx] + 3) & ~3u;
  }
  ok = PR_TRUE;

done:
  if (tables) {
    for (i = 0; i < numTables; ++i) {
      if (tables[i]) {
        PR_Free(tables[i]);
      }
    }
    PR_Free(tables);
  }
  if (tags) PR_Free(tags);
  if (offsets) PR_Free(offsets);
  if (compLens) PR_Free(compLens);
  if (origLens) PR_Free(origLens);
  if (checksums) PR_Free(checksums);
  if (order) PR_Free(order);
  return ok;
}

/* ------------------------------------------------------------------ */
/* Font file download (synchronous; @font-face files are small)       */
/* ------------------------------------------------------------------ */

static nsresult RZFetchURL(const nsAString& aSpec, nsCString& aData)
{
  nsCOMPtr<nsIURI> uri;
  nsCOMPtr<nsIInputStream> stream;
  nsresult rv;
  char buf[4096];
  PRUint32 n;

  rv = NS_NewURI(getter_AddRefs(uri), aSpec);
  if (NS_FAILED(rv) || !uri) {
    return NS_ERROR_MALFORMED_URI;
  }
  rv = NS_OpenURI(getter_AddRefs(stream), uri);
  if (NS_FAILED(rv) || !stream) {
    return rv;
  }
  aData.Truncate();
  for (;;) {
    rv = stream->Read(buf, sizeof(buf), &n);
    if (NS_FAILED(rv)) {
      return rv;
    }
    if (n == 0) {
      break;
    }
    aData.Append(buf, n);
  }
  return (aData.Length() > 0) ? NS_OK : NS_ERROR_FILE_NOT_FOUND;
}

/* ------------------------------------------------------------------ */
/* Platform registration                                               */
/* ------------------------------------------------------------------ */

static nsresult RZWriteTempFontFile(const char* aData, PRUint32 aLen,
                                    nsCString& aPathOut)
{
  static PRUint32 sCounter = 0;
  char pathBuf[1024];
  const char* dir = nsnull;
  FILE* f;

#if defined(XP_WIN)
  char dirBuf[1024];
  DWORD dirLen = GetTempPathA(sizeof(dirBuf), dirBuf);
  if (dirLen == 0 || dirLen > sizeof(dirBuf)) {
    return NS_ERROR_FAILURE;
  }
  if (GetTempFileNameA(dirBuf, "rzf", 0, pathBuf) == 0) {
    return NS_ERROR_FAILURE;
  }
#else
  dir = getenv("TMPDIR");
  if (!dir || !*dir) {
    dir = "/tmp";
  }
  ++sCounter;
  PR_snprintf(pathBuf, sizeof(pathBuf), "%s/rzfont-%lu-%lu.ttf",
              dir, (unsigned long)PR_Now(), (unsigned long)sCounter);
#endif

  f = fopen(pathBuf, "wb");
  if (!f) {
    return NS_ERROR_FAILURE;
  }
  if (fwrite(aData, 1, aLen, f) != aLen) {
    fclose(f);
    return NS_ERROR_FAILURE;
  }
  fclose(f);
  aPathOut.Assign(pathBuf);
  return NS_OK;
}

#if defined(XP_WIN)
typedef HANDLE (WINAPI *PFNAddFontMemResourceEx)(void*, DWORD, void*, DWORD*);
#endif

/* Register raw sfnt data with the platform font system.  Never imports a
   Win2000+ font API unconditionally. */
static nsresult RZRegisterFontData(const char* aData, PRUint32 aLen)
{
#if defined(XP_UNIX) && defined(MOZ_ENABLE_XFT)
  /* Fontconfig: add as an application font of the current config.  The
     temp file is intentionally never deleted; fontconfig may re-read it. */
  nsCString path;
  nsresult rv = RZWriteTempFontFile(aData, aLen, path);
  if (NS_FAILED(rv)) {
    return rv;
  }
  if (FcConfigAppFontAddFile(0, (const FcChar8*)path.get()) != FcTrue) {
    return NS_ERROR_FAILURE;
  }
  return NS_OK;
#elif defined(XP_WIN)
  HMODULE gdi = GetModuleHandleA("gdi32.dll");
  if (gdi) {
    PFNAddFontMemResourceEx addMem =
      (PFNAddFontMemResourceEx)GetProcAddress(gdi, "AddFontMemResourceEx");
    if (addMem) {
      DWORD count = 0;
      HANDLE h = addMem((void*)aData, (DWORD)aLen, nsnull, &count);
      if (h && count > 0) {
        return NS_OK;
      }
    }
  }
  /* Win95 fallback: temp file + AddFontResourceA (present since Win3.1). */
  {
    nsCString path;
    nsresult rv = RZWriteTempFontFile(aData, aLen, path);
    if (NS_FAILED(rv)) {
      return rv;
    }
    if (AddFontResourceA(path.get()) == 0) {
      return NS_ERROR_FAILURE;
    }
    return NS_OK;
  }
#else
  /* No user-font API on this platform: accept silently. */
  (void)aData;
  (void)aLen;
  return NS_OK;
#endif
}

/* ------------------------------------------------------------------ */
/* Public entry point used by layout/style/nsCSSParser.cpp             */
/* ------------------------------------------------------------------ */

static nsresult RZLoadUserFontFace(const nsAString& aFamily,
                                   const nsAString& aURLSpec)
{
  static nsVoidArray seenURLs;
  static PRLock* seenLock = nsnull;
  nsCAutoString spec;
  nsCString data;
  nsCString sfnt;
  const char* raw;
  PRUint32 rawLen;
  nsresult rv;
  PRInt32 i;
  PRInt32 count;
  PRBool seen = PR_FALSE;

  (void)aFamily; /* platform matching is by the font's own name table */
  NS_ConvertUTF16toUTF8 conv(aURLSpec);
  spec.Assign(conv);

  if (!seenLock) {
    seenLock = PR_NewLock();
  }
  if (seenLock) {
    PR_Lock(seenLock);
  }
  count = seenURLs.Count();
  for (i = 0; i < count; ++i) {
    nsCString* s = NS_STATIC_CAST(nsCString*, seenURLs.ElementAt(i));
    if (s && s->Equals(spec)) {
      seen = PR_TRUE;
      break;
    }
  }
  if (!seen) {
    nsCString* copy = new nsCString(spec);
    if (copy) {
      seenURLs.AppendElement(copy);
    }
  }
  if (seenLock) {
    PR_Unlock(seenLock);
  }
  if (seen) {
    return NS_OK;
  }

  rv = RZFetchURL(aURLSpec, data);
  if (NS_FAILED(rv)) {
    return rv;
  }

  raw = data.get();
  rawLen = data.Length();
  if (RZIsWOFF(raw, rawLen)) {
    if (!RZDecodeWOFF(raw, rawLen, sfnt)) {
      return NS_ERROR_INVALID_ARG;
    }
    raw = sfnt.get();
    rawLen = sfnt.Length();
  } else if (!RZIsRawSfnt(raw, rawLen)) {
    return NS_ERROR_INVALID_ARG;
  }

  return RZRegisterFontData(raw, rawLen);
}

#endif /* nsRZUserFontSet_h__ */
