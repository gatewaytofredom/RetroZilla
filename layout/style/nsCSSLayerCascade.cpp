/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
// vim:cindent:tabstop=2:expandtab:shiftwidth=2:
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
 * Portions created by the Initial Developer are Copyright (C) 1998
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *   Pierre Phaneuf <pp@ludusdesign.com>
 *   Daniel Glazman <glazman@netscape.com>
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either of the GNU General Public License Version 2 or later (the "GPL"),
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


/* RetroZilla (card 193): CSS cascade layer (@layer) translation unit.
   Compiled as its own TU (listed in Makefile.in); it defines
   RZ_STYLE_SHEET_LAYER_TU and includes nsCSSStyleSheet.cpp, whose guard
   skips the non-layer code in this TU.  Contents: per-sheet layer
   registries (RZSheetLayerEntry), the global layer tree (RZLayerNode /
   RZLayerTree) with nesting flattening, and per-cascade rule layer rank
   tracking (RuleLayerRankEntry / RZLayeredCascadeEntry). */

#define RZ_STYLE_SHEET_LAYER_TU
#include "nsCSSStyleSheet.cpp"

//--------------------------------
// RetroZilla (card 144): CSS Cascade Layers (@layer) document-wide cascade
// ordering and !important layer rank tracking.
//--------------------------------



RZSheetLayerEntry* sRZSheetLayers = nsnull;
static PRInt32 sRZAnonLayerSeq = 0;

RZSheetLayerEntry*
RZFindSheetLayerEntry(const nsICSSStyleSheet* aSheet)
{
  if (!aSheet)
    return nsnull;
  RZSheetLayerEntry* cur = sRZSheetLayers;
  while (cur) {
    if (cur->mSheet == aSheet)
      return cur;
    cur = cur->mNext;
  }
  return nsnull;
}

static RZSheetLayerEntry*
RZGetOrCreateSheetLayerEntry(const nsICSSStyleSheet* aSheet)
{
  RZSheetLayerEntry* entry = RZFindSheetLayerEntry(aSheet);
  if (entry)
    return entry;
  entry = new RZSheetLayerEntry(aSheet);
  if (!entry)
    return nsnull;
  entry->mNext = sRZSheetLayers;
  sRZSheetLayers = entry;
  return entry;
}

void
RZCloneSheetLayers(const nsICSSStyleSheet* aSrc, const nsICSSStyleSheet* aDst)
{
  RZSheetLayerEntry* src = RZFindSheetLayerEntry(aSrc);
  if (!src || !aDst)
    return;
  RZSheetLayerEntry* dst = RZGetOrCreateSheetLayerEntry(aDst);
  if (!dst)
    return;
  PRInt32 i;
  for (i = 0; i < src->mLayers.Count(); ++i) {
    nsString* nm = NS_STATIC_CAST(nsString*, src->mLayers.ElementAt(i));
    nsString* copy = new nsString(nm ? *nm : EmptyString());
    if (copy) {
      dst->mLayers.AppendElement(copy);
    }
  }
}

void
RZDestroySheetLayers(const nsICSSStyleSheet* aSheet)
{
  if (!aSheet)
    return;
  RZSheetLayerEntry** pp = &sRZSheetLayers;
  while (*pp) {
    if ((*pp)->mSheet == aSheet) {
      RZSheetLayerEntry* doomed = *pp;
      *pp = doomed->mNext;
      delete doomed;
      return;
    }
    pp = &((*pp)->mNext);
  }
}

PRInt32
RZSheetRegisterLayer(nsICSSStyleSheet* aSheet, const nsAString& aName)
{
  if (!aSheet)
    return -1;
  RZSheetLayerEntry* entry = RZGetOrCreateSheetLayerEntry(aSheet);
  if (!entry)
    return -1;
  nsAutoString canonical(aName);
  if (canonical.IsEmpty() ||
      canonical[canonical.Length() - 1] == PRUnichar('.')) {
    canonical.Append(PRUnichar(1));
    canonical.AppendLiteral("anon_");
    canonical.AppendInt(++sRZAnonLayerSeq);
  } else {
    PRInt32 count = entry->mLayers.Count();
    PRInt32 i;
    for (i = 0; i < count; ++i) {
      nsString* existing = NS_STATIC_CAST(nsString*, entry->mLayers.ElementAt(i));
      if (existing && existing->Equals(canonical)) {
        return i;
      }
    }
  }
  nsString* copy = new nsString(canonical);
  if (!copy)
    return -1;
  entry->mLayers.AppendElement(copy);
  return entry->mLayers.Count() - 1;
}

PRBool
RZSheetGetLayerName(nsICSSStyleSheet* aSheet, PRInt32 aIndex, nsAString& aOutName)
{
  aOutName.Truncate();
  if (!aSheet || aIndex < 0)
    return PR_FALSE;
  RZSheetLayerEntry* entry = RZFindSheetLayerEntry(aSheet);
  if (!entry || aIndex >= entry->mLayers.Count())
    return PR_FALSE;
  nsString* nm = NS_STATIC_CAST(nsString*, entry->mLayers.ElementAt(aIndex));
  if (!nm)
    return PR_FALSE;
  aOutName.Assign(*nm);
  return PR_TRUE;
}





struct RuleCascadeData;

struct RZLayeredCascadeEntry {
  nsIStyleRuleProcessor* mProcessor;
  RuleCascadeData*       mCascade;
  RZLayeredCascadeEntry* mNext;
};

static RZLayeredCascadeEntry* sRZLayeredCascades = nsnull;

void
RZRegisterLayeredCascade(nsIStyleRuleProcessor* aProcessor,
                         RuleCascadeData* aCascade)
{
  RZLayeredCascadeEntry* entry = new RZLayeredCascadeEntry();
  if (!entry)
    return;
  entry->mProcessor = aProcessor;
  entry->mCascade = aCascade;
  entry->mNext = sRZLayeredCascades;
  sRZLayeredCascades = entry;
}

void
RZUnregisterLayeredCascade(RuleCascadeData* aCascade)
{
  RZLayeredCascadeEntry** pp = &sRZLayeredCascades;
  while (*pp) {
    if ((*pp)->mCascade == aCascade) {
      RZLayeredCascadeEntry* doomed = *pp;
      *pp = doomed->mNext;
      delete doomed;
      return;
    }
    pp = &((*pp)->mNext);
  }
}


PRBool
RZRuleProcessorHasLayers(nsIStyleRuleProcessor* aProcessor,
                         nsPresContext* aPresContext)
{
  if (!sRZLayeredCascades || !aProcessor || !aPresContext)
    return PR_FALSE;
  nsIAtom* medium = aPresContext->Medium();
  RZLayeredCascadeEntry* cur = sRZLayeredCascades;
  while (cur) {
    if (cur->mProcessor == aProcessor && cur->mCascade &&
        cur->mCascade->mMedium == medium) {
      return PR_TRUE;
    }
    cur = cur->mNext;
  }
  return PR_FALSE;
}

PRInt32
RZRuleProcessorGetRuleLayerRank(nsIStyleRuleProcessor* aProcessor,
                                nsPresContext* aPresContext,
                                nsICSSStyleRule* aRule)
{
  if (!sRZLayeredCascades || !aProcessor || !aPresContext || !aRule)
    return RZ_UNLAYERED_RANK;
  nsIAtom* medium = aPresContext->Medium();
  RZLayeredCascadeEntry* cur = sRZLayeredCascades;
  while (cur) {
    if (cur->mProcessor == aProcessor && cur->mCascade &&
        cur->mCascade->mMedium == medium) {
      RuleLayerRankEntry* entry = NS_STATIC_CAST(RuleLayerRankEntry*,
          PL_DHashTableOperate(&cur->mCascade->mRuleLayerRanks, aRule,
                               PL_DHASH_LOOKUP));
      if (PL_DHASH_ENTRY_IS_BUSY(entry)) {
        return entry->mRank;
      }
      return RZ_UNLAYERED_RANK;
    }
    cur = cur->mNext;
  }
  return RZ_UNLAYERED_RANK;
}

/* RetroZilla (card 193): the seam TU for this block defines RZ_STYLE_SHEET_LAYER_TU and
   includes this file; the guard below skips everything after the block
   in that TU so the block is compiled exactly once per TU. */

