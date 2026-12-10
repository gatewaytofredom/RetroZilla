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
 * The Original Code is RetroZilla.
 *
 * The Initial Developer of the Original Code is
 * Netscape Communications Corporation.
 * Portions created by the Initial Developer are Copyright (C) 2026
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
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

#include "nsCSSParserInternal.h"
#include "nsCSSAnimations.h"
#include "nsTArray.h"
#include "nsAutoPtr.h"
#include "nsContentUtils.h"

static PRBool
RZPackListOrSingle(nsresult& aErrorCode, const nsTArray<nsCSSValue>& aItems,
                   nsCSSValue& aOut)
{
  PRUint32 count = aItems.Length();
  if (count == 0) {
    return PR_FALSE;
  }
  if (count == 1) {
    aOut = aItems[0];
    return PR_TRUE;
  }
  nsCSSValue::Array* arr = nsCSSValue::Array::Create(PRUint16(count));
  if (!arr) {
    aErrorCode = NS_ERROR_OUT_OF_MEMORY;
    return PR_FALSE;
  }
  PRUint32 i;
  for (i = 0; i < count; i++) {
    arr->Item(PRUint16(i)) = aItems[i];
  }
  aOut.SetArrayValue(arr, eCSSUnit_Array);
  return PR_TRUE;
}

PRBool
CSSParserImpl::ParseKeyframesRule(nsresult& aErrorCode,
                                  RuleAppendFunc aAppendFunc,
                                  void* aData)
{
  if (!nsContentUtils::GetBoolPref("layout.css.animations.enabled", PR_TRUE)) {
    return SkipAtRule(aErrorCode);
  }
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Ident != mToken.mType && eCSSToken_String != mToken.mType) {
    UngetToken();
    return SkipAtRule(aErrorCode);
  }
  if (eCSSToken_Ident == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("none")) {
    UngetToken();
    return SkipAtRule(aErrorCode);
  }

  nsAutoString name(mToken.mIdent);
  if (!ExpectSymbol(aErrorCode, '{', PR_TRUE)) {
    return SkipAtRule(aErrorCode);
  }

  nsRefPtr<nsCSSKeyframesRule> rule = new nsCSSKeyframesRule(name);
  if (!rule) {
    aErrorCode = NS_ERROR_OUT_OF_MEMORY;
    return PR_FALSE;
  }

  for (;;) {
    if (!GetToken(aErrorCode, PR_TRUE)) {
      break;
    }
    if (eCSSToken_Symbol == mToken.mType && '}' == mToken.mSymbol) {
      break;
    }
    UngetToken();

    // Parse keyframe selector list: from | to | <percentage> [, ...]
    nsAutoString keyText;
    PRBool validSelector = PR_TRUE;
    for (;;) {
      if (!GetToken(aErrorCode, PR_TRUE)) {
        validSelector = PR_FALSE;
        break;
      }
      if (eCSSToken_Ident == mToken.mType) {
        if (mToken.mIdent.LowerCaseEqualsLiteral("from") ||
            mToken.mIdent.LowerCaseEqualsLiteral("to")) {
          if (!keyText.IsEmpty()) {
            keyText.AppendLiteral(", ");
          }
          keyText.Append(mToken.mIdent);
        } else {
          validSelector = PR_FALSE;
          break;
        }
      } else if (eCSSToken_Percentage == mToken.mType) {
        if (mToken.mNumber < 0.0f || mToken.mNumber > 100.0f) {
          validSelector = PR_FALSE;
          break;
        }
        if (!keyText.IsEmpty()) {
          keyText.AppendLiteral(", ");
        }
        keyText.AppendFloat(mToken.mNumber * 100.0f);
        keyText.Append(PRUnichar('%'));
      } else {
        validSelector = PR_FALSE;
        break;
      }

      if (!GetToken(aErrorCode, PR_TRUE)) {
        validSelector = PR_FALSE;
        break;
      }
      if (eCSSToken_Symbol == mToken.mType && ',' == mToken.mSymbol) {
        continue;
      }
      UngetToken();
      break;
    }

    if (!validSelector || keyText.IsEmpty()) {
      SkipUntil(aErrorCode, '}');
      continue;
    }

    nsCSSDeclaration* decl = ParseDeclarationBlock(aErrorCode, PR_TRUE);
    if (!decl) {
      continue;
    }
    nsRefPtr<nsCSSKeyframeRule> kf = new nsCSSKeyframeRule(keyText, decl);
    if (!kf) {
      decl->RuleAbort();
      aErrorCode = NS_ERROR_OUT_OF_MEMORY;
      return PR_FALSE;
    }
    rule->AppendKeyframeRule(kf);
  }

  (*aAppendFunc)(rule, aData);
  return PR_TRUE;
}

PRBool
CSSParserImpl::ParseTimingFunctionValue(nsresult& aErrorCode, nsCSSValue& aValue)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Ident == mToken.mType) {
    nsCSSKeyword kw = nsCSSKeywords::LookupKeyword(mToken.mIdent);
    PRInt32 val = 0;
    if (nsCSSProps::FindKeyword(kw, nsCSSProps::kTimingFunctionKTable, val)) {
      aValue.SetIntValue(val, eCSSUnit_Enumerated);
      return PR_TRUE;
    }
    UngetToken();
    return PR_FALSE;
  }
  if (eCSSToken_Function == mToken.mType) {
    if (mToken.mIdent.LowerCaseEqualsLiteral("cubic-bezier")) {
      if (!ExpectSymbol(aErrorCode, '(', PR_TRUE)) {
        return PR_FALSE;
      }
      nsCSSValue nums[4];
      PRInt32 idx;
      for (idx = 0; idx < 4; idx++) {
        if (!ParseVariant(aErrorCode, nums[idx], VARIANT_NUMBER, nsnull)) {
          SkipUntil(aErrorCode, ')');
          return PR_FALSE;
        }
        if (idx < 3 && !ExpectSymbol(aErrorCode, ',', PR_TRUE)) {
          SkipUntil(aErrorCode, ')');
          return PR_FALSE;
        }
      }
      if (!ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
        return PR_FALSE;
      }
      float x1 = nums[0].GetFloatValue();
      float x2 = nums[2].GetFloatValue();
      if (x1 < 0.0f || x1 > 1.0f || x2 < 0.0f || x2 > 1.0f) {
        return PR_FALSE;
      }
      nsCSSValue::Array* arr = nsCSSValue::Array::Create(5);
      if (!arr) {
        aErrorCode = NS_ERROR_OUT_OF_MEMORY;
        return PR_FALSE;
      }
      arr->Item(0).SetStringValue(NS_LITERAL_STRING("cubic-bezier"), eCSSUnit_String);
      for (idx = 0; idx < 4; idx++) {
        arr->Item(PRUint16(idx + 1)) = nums[idx];
      }
      aValue.SetArrayValue(arr, eCSSUnit_Array);
      return PR_TRUE;
    }
    if (mToken.mIdent.LowerCaseEqualsLiteral("steps")) {
      if (!ExpectSymbol(aErrorCode, '(', PR_TRUE)) {
        return PR_FALSE;
      }
      nsCSSValue countVal;
      if (!ParseVariant(aErrorCode, countVal, VARIANT_INTEGER, nsnull) ||
          countVal.GetIntValue() <= 0) {
        SkipUntil(aErrorCode, ')');
        return PR_FALSE;
      }
      nsCSSValue dirVal;
      PRBool hasDir = PR_FALSE;
      if (GetToken(aErrorCode, PR_TRUE)) {
        if (eCSSToken_Symbol == mToken.mType && ',' == mToken.mSymbol) {
          if (!GetToken(aErrorCode, PR_TRUE) || eCSSToken_Ident != mToken.mType) {
            SkipUntil(aErrorCode, ')');
            return PR_FALSE;
          }
          if (mToken.mIdent.LowerCaseEqualsLiteral("start")) {
            dirVal.SetIntValue(NS_STYLE_TIMING_FUNCTION_STEP_START, eCSSUnit_Enumerated);
            hasDir = PR_TRUE;
          } else if (mToken.mIdent.LowerCaseEqualsLiteral("end")) {
            dirVal.SetIntValue(NS_STYLE_TIMING_FUNCTION_STEP_END, eCSSUnit_Enumerated);
            hasDir = PR_TRUE;
          } else {
            SkipUntil(aErrorCode, ')');
            return PR_FALSE;
          }
        } else {
          UngetToken();
        }
      }
      if (!ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
        return PR_FALSE;
      }
      nsCSSValue::Array* arr = nsCSSValue::Array::Create(hasDir ? 3 : 2);
      if (!arr) {
        aErrorCode = NS_ERROR_OUT_OF_MEMORY;
        return PR_FALSE;
      }
      arr->Item(0).SetStringValue(NS_LITERAL_STRING("steps"), eCSSUnit_String);
      arr->Item(1) = countVal;
      if (hasDir) {
        arr->Item(2) = dirVal;
      }
      aValue.SetArrayValue(arr, eCSSUnit_Array);
      return PR_TRUE;
    }
  }
  UngetToken();
  return PR_FALSE;
}

PRBool
CSSParserImpl::ParseSingleAnimItem(nsresult& aErrorCode,
                                   nsCSSProperty aPropID, nsCSSValue& aVal)
{
  switch (aPropID) {
    case eCSSProperty_animation_name:
    case eCSSProperty_transition_property: {
      if (!GetToken(aErrorCode, PR_TRUE)) {
        return PR_FALSE;
      }
      if (eCSSToken_Ident == mToken.mType) {
        if (mToken.mIdent.LowerCaseEqualsLiteral("none")) {
          aVal.SetNoneValue();
          return PR_TRUE;
        }
        if (eCSSProperty_transition_property == aPropID &&
            mToken.mIdent.LowerCaseEqualsLiteral("all")) {
          aVal.SetIntValue(eCSSKeyword_all, eCSSUnit_Enumerated);
          return PR_TRUE;
        }
        aVal.SetStringValue(mToken.mIdent, eCSSUnit_String);
        return PR_TRUE;
      }
      if (eCSSProperty_animation_name == aPropID &&
          eCSSToken_String == mToken.mType) {
        aVal.SetStringValue(mToken.mIdent, eCSSUnit_String);
        return PR_TRUE;
      }
      UngetToken();
      return PR_FALSE;
    }
    case eCSSProperty_animation_duration:
    case eCSSProperty_transition_duration: {
      if (!ParseVariant(aErrorCode, aVal, VARIANT_TIME, nsnull)) {
        return PR_FALSE;
      }
      if (aVal.GetFloatValue() < 0.0f) {
        return PR_FALSE;
      }
      return PR_TRUE;
    }
    case eCSSProperty_animation_delay:
    case eCSSProperty_transition_delay: {
      return ParseVariant(aErrorCode, aVal, VARIANT_TIME, nsnull);
    }
    case eCSSProperty_animation_timing_function:
    case eCSSProperty_transition_timing_function: {
      return ParseTimingFunctionValue(aErrorCode, aVal);
    }
    case eCSSProperty_animation_iteration_count: {
      if (GetToken(aErrorCode, PR_TRUE)) {
        if (eCSSToken_Ident == mToken.mType &&
            mToken.mIdent.LowerCaseEqualsLiteral("infinite")) {
          aVal.SetIntValue(eCSSKeyword_infinite, eCSSUnit_Enumerated);
          return PR_TRUE;
        }
        UngetToken();
      }
      if (!ParseVariant(aErrorCode, aVal, VARIANT_NUMBER, nsnull)) {
        return PR_FALSE;
      }
      if (aVal.GetFloatValue() < 0.0f) {
        return PR_FALSE;
      }
      return PR_TRUE;
    }
    case eCSSProperty_animation_direction:
      return ParseVariant(aErrorCode, aVal, VARIANT_KEYWORD,
                          nsCSSProps::kAnimationDirectionKTable);
    case eCSSProperty_animation_fill_mode:
      return ParseVariant(aErrorCode, aVal, VARIANT_KEYWORD,
                          nsCSSProps::kAnimationFillModeKTable);
    case eCSSProperty_animation_play_state:
      return ParseVariant(aErrorCode, aVal, VARIANT_KEYWORD,
                          nsCSSProps::kAnimationPlayStateKTable);
    default:
      return PR_FALSE;
  }
}

PRBool
CSSParserImpl::ParseAnimationOrTransitionList(nsresult& aErrorCode,
                                              nsCSSProperty aPropID)
{
  if (!nsContentUtils::GetBoolPref("layout.css.animations.enabled", PR_TRUE)) {
    return PR_FALSE;
  }

  nsTArray<nsCSSValue> items;
  for (;;) {
    nsCSSValue item;
    if (!ParseSingleAnimItem(aErrorCode, aPropID, item)) {
      return PR_FALSE;
    }
    items.AppendElement(item);
    if (!GetToken(aErrorCode, PR_TRUE)) {
      break;
    }
    if (eCSSToken_Symbol == mToken.mType && ',' == mToken.mSymbol) {
      continue;
    }
    UngetToken();
    break;
  }

  if (!ExpectEndProperty(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }

  nsCSSValue out;
  if (!RZPackListOrSingle(aErrorCode, items, out)) {
    return PR_FALSE;
  }
  AppendValue(aPropID, out);
  return PR_TRUE;
}

PRBool
CSSParserImpl::ParseAnimationShorthand(nsresult& aErrorCode)
{
  if (!nsContentUtils::GetBoolPref("layout.css.animations.enabled", PR_TRUE)) {
    return PR_FALSE;
  }
  nsTArray<nsCSSValue> names, durations, timings, delays, iters, dirs, fills, states;

  for (;;) {
    nsCSSValue name, dur, timing, delay, iter, dir, fill, state;
    name.SetNoneValue();
    dur.SetFloatValue(0.0f, eCSSUnit_Seconds);
    timing.SetIntValue(NS_STYLE_TIMING_FUNCTION_EASE, eCSSUnit_Enumerated);
    delay.SetFloatValue(0.0f, eCSSUnit_Seconds);
    iter.SetFloatValue(1.0f, eCSSUnit_Number);
    dir.SetIntValue(NS_STYLE_ANIMATION_DIRECTION_NORMAL, eCSSUnit_Enumerated);
    fill.SetIntValue(NS_STYLE_ANIMATION_FILL_MODE_NONE, eCSSUnit_Enumerated);
    state.SetIntValue(NS_STYLE_ANIMATION_PLAY_STATE_RUNNING, eCSSUnit_Enumerated);

    PRBool gotName = PR_FALSE, gotDur = PR_FALSE, gotTiming = PR_FALSE;
    PRBool gotDelay = PR_FALSE, gotIter = PR_FALSE, gotDir = PR_FALSE;
    PRBool gotFill = PR_FALSE, gotState = PR_FALSE;
    PRBool gotAny = PR_FALSE;

    for (;;) {
      nsCSSValue tmp;
      if (!gotTiming && ParseTimingFunctionValue(aErrorCode, tmp)) {
        timing = tmp;
        gotTiming = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if ((!gotDur || !gotDelay) &&
          ParseVariant(aErrorCode, tmp, VARIANT_TIME, nsnull)) {
        if (!gotDur) {
          if (tmp.GetFloatValue() < 0.0f) {
            return PR_FALSE;
          }
          dur = tmp;
          gotDur = PR_TRUE;
        } else {
          delay = tmp;
          gotDelay = PR_TRUE;
        }
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotIter && GetToken(aErrorCode, PR_TRUE)) {
        if (eCSSToken_Ident == mToken.mType &&
            mToken.mIdent.LowerCaseEqualsLiteral("infinite")) {
          iter.SetIntValue(eCSSKeyword_infinite, eCSSUnit_Enumerated);
          gotIter = PR_TRUE;
          gotAny = PR_TRUE;
          continue;
        }
        UngetToken();
      }
      if (!gotIter && ParseVariant(aErrorCode, tmp, VARIANT_NUMBER, nsnull)) {
        if (tmp.GetFloatValue() < 0.0f) {
          return PR_FALSE;
        }
        iter = tmp;
        gotIter = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotDir && ParseVariant(aErrorCode, tmp, VARIANT_KEYWORD,
                                  nsCSSProps::kAnimationDirectionKTable)) {
        dir = tmp;
        gotDir = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotFill && ParseVariant(aErrorCode, tmp, VARIANT_KEYWORD,
                                   nsCSSProps::kAnimationFillModeKTable)) {
        fill = tmp;
        gotFill = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotState && ParseVariant(aErrorCode, tmp, VARIANT_KEYWORD,
                                    nsCSSProps::kAnimationPlayStateKTable)) {
        state = tmp;
        gotState = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotName && GetToken(aErrorCode, PR_TRUE)) {
        if (eCSSToken_Ident == mToken.mType) {
          if (mToken.mIdent.LowerCaseEqualsLiteral("none")) {
            name.SetNoneValue();
          } else {
            name.SetStringValue(mToken.mIdent, eCSSUnit_String);
          }
          gotName = PR_TRUE;
          gotAny = PR_TRUE;
          continue;
        }
        if (eCSSToken_String == mToken.mType) {
          name.SetStringValue(mToken.mIdent, eCSSUnit_String);
          gotName = PR_TRUE;
          gotAny = PR_TRUE;
          continue;
        }
        UngetToken();
      }
      break;
    }

    if (!gotAny) {
      return PR_FALSE;
    }
    names.AppendElement(name);
    durations.AppendElement(dur);
    timings.AppendElement(timing);
    delays.AppendElement(delay);
    iters.AppendElement(iter);
    dirs.AppendElement(dir);
    fills.AppendElement(fill);
    states.AppendElement(state);

    if (!GetToken(aErrorCode, PR_TRUE)) {
      break;
    }
    if (eCSSToken_Symbol == mToken.mType && ',' == mToken.mSymbol) {
      continue;
    }
    UngetToken();
    break;
  }

  if (!ExpectEndProperty(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }

  nsCSSValue vName, vDur, vTim, vDel, vIter, vDir, vFill, vState;
  if (!RZPackListOrSingle(aErrorCode, names, vName) ||
      !RZPackListOrSingle(aErrorCode, durations, vDur) ||
      !RZPackListOrSingle(aErrorCode, timings, vTim) ||
      !RZPackListOrSingle(aErrorCode, delays, vDel) ||
      !RZPackListOrSingle(aErrorCode, iters, vIter) ||
      !RZPackListOrSingle(aErrorCode, dirs, vDir) ||
      !RZPackListOrSingle(aErrorCode, fills, vFill) ||
      !RZPackListOrSingle(aErrorCode, states, vState)) {
    return PR_FALSE;
  }
  AppendValue(eCSSProperty_animation_name, vName);
  AppendValue(eCSSProperty_animation_duration, vDur);
  AppendValue(eCSSProperty_animation_timing_function, vTim);
  AppendValue(eCSSProperty_animation_delay, vDel);
  AppendValue(eCSSProperty_animation_iteration_count, vIter);
  AppendValue(eCSSProperty_animation_direction, vDir);
  AppendValue(eCSSProperty_animation_fill_mode, vFill);
  AppendValue(eCSSProperty_animation_play_state, vState);
  return PR_TRUE;
}

PRBool
CSSParserImpl::ParseTransitionShorthand(nsresult& aErrorCode)
{
  if (!nsContentUtils::GetBoolPref("layout.css.animations.enabled", PR_TRUE)) {
    return PR_FALSE;
  }
  nsTArray<nsCSSValue> props, durations, timings, delays;

  for (;;) {
    nsCSSValue prop, dur, timing, delay;
    prop.SetIntValue(eCSSKeyword_all, eCSSUnit_Enumerated);
    dur.SetFloatValue(0.0f, eCSSUnit_Seconds);
    timing.SetIntValue(NS_STYLE_TIMING_FUNCTION_EASE, eCSSUnit_Enumerated);
    delay.SetFloatValue(0.0f, eCSSUnit_Seconds);

    PRBool gotProp = PR_FALSE, gotDur = PR_FALSE, gotTiming = PR_FALSE;
    PRBool gotDelay = PR_FALSE, gotAny = PR_FALSE;

    for (;;) {
      nsCSSValue tmp;
      if (!gotTiming && ParseTimingFunctionValue(aErrorCode, tmp)) {
        timing = tmp;
        gotTiming = PR_TRUE;
        gotAny = PR_TRUE;
        continue;
      }
      if ((!gotDur || !gotDelay) &&
          ParseVariant(aErrorCode, tmp, VARIANT_TIME, nsnull)) {
        if (!gotDur) {
          if (tmp.GetFloatValue() < 0.0f) {
            return PR_FALSE;
          }
          dur = tmp;
          gotDur = PR_TRUE;
        } else {
          delay = tmp;
          gotDelay = PR_TRUE;
        }
        gotAny = PR_TRUE;
        continue;
      }
      if (!gotProp && GetToken(aErrorCode, PR_TRUE)) {
        if (eCSSToken_Ident == mToken.mType) {
          if (mToken.mIdent.LowerCaseEqualsLiteral("none")) {
            prop.SetNoneValue();
          } else if (mToken.mIdent.LowerCaseEqualsLiteral("all")) {
            prop.SetIntValue(eCSSKeyword_all, eCSSUnit_Enumerated);
          } else {
            prop.SetStringValue(mToken.mIdent, eCSSUnit_String);
          }
          gotProp = PR_TRUE;
          gotAny = PR_TRUE;
          continue;
        }
        UngetToken();
      }
      break;
    }

    if (!gotAny) {
      return PR_FALSE;
    }
    props.AppendElement(prop);
    durations.AppendElement(dur);
    timings.AppendElement(timing);
    delays.AppendElement(delay);

    if (!GetToken(aErrorCode, PR_TRUE)) {
      break;
    }
    if (eCSSToken_Symbol == mToken.mType && ',' == mToken.mSymbol) {
      continue;
    }
    UngetToken();
    break;
  }

  if (!ExpectEndProperty(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }

  nsCSSValue vProp, vDur, vTim, vDel;
  if (!RZPackListOrSingle(aErrorCode, props, vProp) ||
      !RZPackListOrSingle(aErrorCode, durations, vDur) ||
      !RZPackListOrSingle(aErrorCode, timings, vTim) ||
      !RZPackListOrSingle(aErrorCode, delays, vDel)) {
    return PR_FALSE;
  }
  AppendValue(eCSSProperty_transition_property, vProp);
  AppendValue(eCSSProperty_transition_duration, vDur);
  AppendValue(eCSSProperty_transition_timing_function, vTim);
  AppendValue(eCSSProperty_transition_delay, vDel);
  return PR_TRUE;
}
