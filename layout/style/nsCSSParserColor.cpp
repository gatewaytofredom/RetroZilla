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
 * Portions created by the Initial Developer are Copyright (C) 1998
 * the Initial Developer. All Rights Reserved.
 *
 * Contributor(s):
 *   emk <VYV03354@nifty.ne.jp>
 *   Daniel Glazman <glazman@netscape.com>
 *   L. David Baron <dbaron@dbaron.org>
 *   Boris Zbarsky <bzbarsky@mit.edu>
 *   Mats Palmgren <mats.palmgren@bredband.net>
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

/* RetroZilla (card 193): CSS color parsing translation unit
   (ParseColor, ParseColorComponent, ParseColorOpacity, CSS Color 4/5:
   rgb()/hsl() space syntax, hex4/hex8, color-mix(), light-dark(),
   oklab()/oklch()).  Compiled as its own TU (listed in Makefile.in). */

#include "nsCSSParserInternal.h"

// The types to pass to ParseColorComponent.  These correspond to the
// various datatypes that can go within rgb().
#define COLOR_TYPE_UNKNOWN 0
#define COLOR_TYPE_INTEGERS 1
#define COLOR_TYPE_PERCENTAGES 2

/* RetroZilla (card 166): CSS Color 4 4-digit (#RGBA) and 8-digit
   (#RRGGBBAA) hex colors. The 4-digit form replicates each digit, matching
   the expansion rule of the 3-digit form. Returns PR_FALSE for any other
   length or non-hex digit. */
static PRBool
RZParseHex4Or8Color(const nsString& aHex, nscolor& aResult)
{
  PRUint32 len = aHex.Length();
  PRUint32 digits[8];
  PRUint32 i;
  if (len != 4 && len != 8) {
    return PR_FALSE;
  }
  for (i = 0; i < len; i++) {
    PRUnichar ch = aHex.CharAt(i);
    if (ch >= PRUnichar('0') && ch <= PRUnichar('9')) {
      digits[i] = (PRUint32)(ch - PRUnichar('0'));
    } else if (ch >= PRUnichar('a') && ch <= PRUnichar('f')) {
      digits[i] = (PRUint32)(ch - PRUnichar('a')) + 10;
    } else if (ch >= PRUnichar('A') && ch <= PRUnichar('F')) {
      digits[i] = (PRUint32)(ch - PRUnichar('A')) + 10;
    } else {
      return PR_FALSE;
    }
  }
  PRUint8 r, g, b, a;
  if (len == 4) {
    r = (PRUint8)((digits[0] << 4) | digits[0]);
    g = (PRUint8)((digits[1] << 4) | digits[1]);
    b = (PRUint8)((digits[2] << 4) | digits[2]);
    a = (PRUint8)((digits[3] << 4) | digits[3]);
  } else {
    r = (PRUint8)((digits[0] << 4) | digits[1]);
    g = (PRUint8)((digits[2] << 4) | digits[3]);
    b = (PRUint8)((digits[4] << 4) | digits[5]);
    a = (PRUint8)((digits[6] << 4) | digits[7]);
  }
  aResult = NS_RGBA(r, g, b, a);
  return PR_TRUE;
}

/* RetroZilla (card 166): CSS Color 4 oklab() to linear-light sRGB
   (Bjorn Ottosson's reference matrices). */
static void
RZOkLabToLinearSRGB(double aL, double aA, double aB,
                    double& aR, double& aG, double& aBl)
{
  double l_ = aL + 0.3963377774 * aA + 0.2158037573 * aB;
  double m_ = aL - 0.1055613458 * aA - 0.0638541728 * aB;
  double s_ = aL - 0.0894841775 * aA - 1.2914855480 * aB;
  double l = l_ * l_ * l_;
  double m = m_ * m_ * m_;
  double s = s_ * s_ * s_;
  aR  = +4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
  aG  = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
  aBl = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
}

/* RetroZilla (card 166): linear-light sRGB channel to an 8-bit sRGB channel
   (IEC 61966-2-1 transfer function, clamped to the sRGB gamut). */
static PRUint8
RZLinearSRGBTo8(double aC)
{
  double v;
  if (aC <= 0.0031308) {
    v = 12.92 * aC;
  } else {
    v = 1.055 * pow(aC, 1.0 / 2.4) - 0.055;
  }
  if (v < 0.0) v = 0.0;
  if (v > 1.0) v = 1.0;
  return (PRUint8)(v * 255.0 + 0.5);
}

/* RetroZilla (card 166): oklch(L C H) / oklab(L a b) with alpha in [0,1]
   converted to an nscolor in sRGB. */
static nscolor
RZOkColorToNSColor(double aL, double aX, double aY, PRBool aIsLch, double aAlpha)
{
  double a, b;
  if (aIsLch) {
    double hRad = aY * 3.14159265358979323846 / 180.0;
    a = aX * cos(hRad);
    b = aX * sin(hRad);
  } else {
    a = aX;
    b = aY;
  }
  double r, g, bl;
  RZOkLabToLinearSRGB(aL, a, b, r, g, bl);
  PRUint8 alpha8 = (PRUint8)(aAlpha * 255.0 + 0.5);
  return NS_RGBA(RZLinearSRGBTo8(r), RZLinearSRGBTo8(g), RZLinearSRGBTo8(bl),
                 alpha8);
}

PRBool CSSParserImpl::ParseColor(nsresult& aErrorCode, nsCSSValue& aValue)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorEOF);
    return PR_FALSE;
  }

  nsCSSToken* tk = &mToken;
  nscolor rgba;
  switch (tk->mType) {
    case eCSSToken_ID:
    case eCSSToken_Ref:
      // #xxyyzz, plus CSS Color 4 #rgba / #rrggbbaa (card 166)
      if (NS_HexToRGB(tk->mIdent, &rgba)) {
        aValue.SetColorValue(rgba);
        return PR_TRUE;
      }
      if (RZParseHex4Or8Color(tk->mIdent, rgba)) {
        aValue.SetColorValue(rgba);
        return PR_TRUE;
      }
      break;

    case eCSSToken_Ident:
      if (NS_ColorNameToRGB(tk->mIdent, &rgba)) {
        aValue.SetStringValue(tk->mIdent, eCSSUnit_String);
        return PR_TRUE;
      }
      else {
        nsCSSKeyword keyword = nsCSSKeywords::LookupKeyword(tk->mIdent);
        if (eCSSKeyword_UNKNOWN < keyword) { // known keyword
          PRInt32 value;
          if (nsCSSProps::FindKeyword(keyword, nsCSSProps::kColorKTable, value)) {
            aValue.SetIntValue(value, eCSSUnit_Integer);
            return PR_TRUE;
          }
        }
      }
      break;
    case eCSSToken_Function:
      if (mToken.mIdent.LowerCaseEqualsLiteral("rgb") ||
          mToken.mIdent.LowerCaseEqualsLiteral("-moz-rgba") ||
          (mHandleAlphaColors && mToken.mIdent.LowerCaseEqualsLiteral("rgba"))) {
        PRBool isRgba = !mToken.mIdent.LowerCaseEqualsLiteral("rgb");
        PRUint8 r, g, b, a = 255;
        PRInt32 type = COLOR_TYPE_UNKNOWN;
        if (!ExpectSymbol(aErrorCode, '(', PR_FALSE) ||
            !ParseColorComponent(aErrorCode, r, type, 0)) {
          return PR_FALSE;
        }
        if (ExpectSymbol(aErrorCode, ',', PR_TRUE)) {
          // Comma-separated: rgb(r, g, b) or rgba(r, g, b, a)
          if (!ParseColorComponent(aErrorCode, g, type, ',')) {
            return PR_FALSE;
          }
          if (!isRgba) {
            if (ParseColorComponent(aErrorCode, b, type, ')')) {
              aValue.SetColorValue(NS_RGB(r, g, b));
              return PR_TRUE;
            }
          } else {
            if (ParseColorComponent(aErrorCode, b, type, ',') &&
                ParseColorOpacity(aErrorCode, a)) {
              aValue.SetColorValue(NS_RGBA(r, g, b, a));
              return PR_TRUE;
            }
          }
          return PR_FALSE;
        }
        // Space-separated CSS Color 4: rgb(r g b) or rgb(r g b / a)
        if (!ParseColorComponent(aErrorCode, g, type, 0) ||
            !ParseColorComponent(aErrorCode, b, type, 0)) {
          return PR_FALSE;
        }
        if (ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
          aValue.SetColorValue(NS_RGB(r, g, b));
          return PR_TRUE;
        }
        if (ExpectSymbol(aErrorCode, '/', PR_TRUE) &&
            ParseColorOpacity(aErrorCode, a)) {
          aValue.SetColorValue(NS_RGBA(r, g, b, a));
          return PR_TRUE;
        }
        return PR_FALSE;
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("hsl")) {
        // hsl ( hue , saturation , lightness ) or hsl(h s l [/ a])
        if (ParseHSLColor(aErrorCode, rgba, ')')) {
          aValue.SetColorValue(rgba);
          return PR_TRUE;
        }
        return PR_FALSE;
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("-moz-hsla") ||
               (mHandleAlphaColors && mToken.mIdent.LowerCaseEqualsLiteral("hsla"))) {
        // hsla ( hue , saturation , lightness , opacity ) or hsla(h s l / a)
        PRUint8 a;
        if (ParseHSLColor(aErrorCode, rgba, ',') &&
            ParseColorOpacity(aErrorCode, a)) {
          aValue.SetColorValue(NS_RGBA(NS_GET_R(rgba), NS_GET_G(rgba),
                                       NS_GET_B(rgba), a));
          return PR_TRUE;
        }
        return PR_FALSE;
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("light-dark")) {
        return ParseLightDarkColor(aErrorCode, aValue);
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("color-mix")) {
        // RetroZilla (card 166): color-mix(in srgb, c1 p1, c2 p2)
        return ParseColorMix(aErrorCode, aValue);
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("oklch")) {
        // RetroZilla (card 166): oklch(L C H [/ A])
        return ParseOkColor(aErrorCode, aValue, PR_TRUE);
      }
      else if (mToken.mIdent.LowerCaseEqualsLiteral("oklab")) {
        // RetroZilla (card 166): oklab(L a b [/ A])
        return ParseOkColor(aErrorCode, aValue, PR_FALSE);
      }
      break;
    default:
      break;
  }

  // try 'xxyyzz' without '#' prefix for compatibility with IE and Nav4x (bug 23236 and 45804)
  if (mNavQuirkMode && !IsParsingCompoundProperty()) {
    // - If the string starts with 'a-f', the nsCSSScanner builds the
    //   token as a eCSSToken_Ident and we can parse the string as a
    //   'xxyyzz' RGB color.
    // - If it only contains '0-9' digits, the token is a
    //   eCSSToken_Number and it must be converted back to a 6
    //   characters string to be parsed as a RGB color.
    // - If it starts with '0-9' and contains any 'a-f', the token is a
    //   eCSSToken_Dimension, the mNumber part must be converted back to
    //   a string and the mIdent part must be appended to that string so
    //   that the resulting string has 6 characters.
    // Note: This is a hack for Nav compatibility.  Do not attempt to
    // simplify it by hacking into the ncCSSScanner.  This would be very
    // bad.
    nsAutoString str;
    char buffer[20];
    switch (tk->mType) {
      case eCSSToken_Ident:
        str.Assign(tk->mIdent);
        break;

      case eCSSToken_Number:
        if (tk->mIntegerValid) {
          PR_snprintf(buffer, sizeof(buffer), "%06d", tk->mInteger);
          str.AssignWithConversion(buffer);
        }
        break;

      case eCSSToken_Dimension:
        if (tk->mIdent.Length() <= 6) {
          PR_snprintf(buffer, sizeof(buffer), "%06.0f", tk->mNumber);
          nsAutoString temp;
          temp.AssignWithConversion(buffer);
          temp.Right(str, 6 - tk->mIdent.Length());
          str.Append(tk->mIdent);
        }
        break;
      default:
        // There is a whole bunch of cases that are
        // not handled by this switch.  Ignore them.
        break;
    }
    if (NS_HexToRGB(str, &rgba)) {
      aValue.SetColorValue(rgba);
      return PR_TRUE;
    }
  }

  // It's not a color
  REPORT_UNEXPECTED_TOKEN(PEColorNotColor);
  UngetToken();
  return PR_FALSE;
}

// RetroZilla (card 144): CSS Color 5 light-dark(<color>, <color>)
PRBool CSSParserImpl::ParseLightDarkArg(nsresult& aErrorCode, nsCSSValue& aValue)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Ident == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("transparent")) {
    aValue.SetColorValue(NS_RGBA(0, 0, 0, 0));
    return PR_TRUE;
  }
  UngetToken();
  return ParseColor(aErrorCode, aValue);
}

PRBool CSSParserImpl::ParseLightDarkColor(nsresult& aErrorCode, nsCSSValue& aValue)
{
  if (mLightDarkDepth >= 16) {
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, '(', PR_FALSE)) {
    return PR_FALSE;
  }
  ++mLightDarkDepth;
  nsCSSValue lightVal, darkVal;
  PRBool ok = ParseLightDarkArg(aErrorCode, lightVal) &&
              ExpectSymbol(aErrorCode, ',', PR_TRUE) &&
              ParseLightDarkArg(aErrorCode, darkVal) &&
              ExpectSymbol(aErrorCode, ')', PR_TRUE);
  --mLightDarkDepth;
  if (!ok) {
    return PR_FALSE;
  }
  // Default color-scheme in RetroZilla is light: resolve to <color1>.
  aValue = lightVal;
  return PR_TRUE;
}

/* RetroZilla (card 166): parse one number-or-percentage argument of
   oklch()/oklab(). Percentages are scaled by aPctScale (1.0 for lightness,
   0.4 for chroma/a/b per the CSS Color 4 reference ranges, 360 for hue). */
PRBool CSSParserImpl::ParseOkNumber(nsresult& aErrorCode, double& aValue,
                                    double aPctScale)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorEOF);
    return PR_FALSE;
  }
  if (eCSSToken_Percentage == mToken.mType) {
    aValue = (double)mToken.mNumber * aPctScale;
    return PR_TRUE;
  }
  if (eCSSToken_Number == mToken.mType) {
    aValue = (double)mToken.mNumber;
    return PR_TRUE;
  }
  if (eCSSToken_Dimension == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("deg")) {
    aValue = (double)mToken.mNumber;
    return PR_TRUE;
  }
  if (eCSSToken_Dimension == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("rad")) {
    aValue = (double)mToken.mNumber * 180.0 / 3.14159265358979323846;
    return PR_TRUE;
  }
  if (eCSSToken_Dimension == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("grad")) {
    aValue = (double)mToken.mNumber * 0.9;
    return PR_TRUE;
  }
  if (eCSSToken_Dimension == mToken.mType &&
      mToken.mIdent.LowerCaseEqualsLiteral("turn")) {
    aValue = (double)mToken.mNumber * 360.0;
    return PR_TRUE;
  }
  REPORT_UNEXPECTED_TOKEN(PEExpectedNumber);
  UngetToken();
  return PR_FALSE;
}

/* RetroZilla (card 166): parse oklch(L C H [/ A]) (aIsLch) or
   oklab(L a b [/ A]) and convert to an sRGB color. */
PRBool CSSParserImpl::ParseOkColor(nsresult& aErrorCode, nsCSSValue& aValue,
                                   PRBool aIsLch)
{
  if (mColorFuncDepth >= 16) {
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, '(', PR_FALSE)) {
    return PR_FALSE;
  }
  ++mColorFuncDepth;
  double l, x, y;
  PRBool ok = ParseOkNumber(aErrorCode, l, 1.0);
  if (ok) ok = ParseOkNumber(aErrorCode, x, 0.4);
  if (ok) ok = ParseOkNumber(aErrorCode, y, aIsLch ? 360.0 : 0.4);
  double alpha = 1.0;
  if (ok) {
    if (!GetToken(aErrorCode, PR_TRUE)) {
      ok = PR_FALSE;
    } else if (mToken.IsSymbol('/')) {
      if (!ParseOkNumber(aErrorCode, alpha, 1.0)) {
        ok = PR_FALSE;
      } else if (!ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
        ok = PR_FALSE;
      }
    } else if (!mToken.IsSymbol(')')) {
      /* not the closing paren: put it back and fail the expect below */
      UngetToken();
      ok = ExpectSymbol(aErrorCode, ')', PR_TRUE);
    }
  }
  --mColorFuncDepth;
  if (!ok) {
    return PR_FALSE;
  }
  if (alpha < 0.0) alpha = 0.0;
  if (alpha > 1.0) alpha = 1.0;
  aValue.SetColorValue(RZOkColorToNSColor(l, x, y, aIsLch, alpha));
  return PR_TRUE;
}

/* RetroZilla (card 166): one color-mix() argument: a color (anything
   ParseColor accepts, including nested color functions) followed by an
   optional percentage. */
PRBool CSSParserImpl::ParseColorMixArg(nsresult& aErrorCode, nscolor& aColor,
                                       float& aPercent, PRBool& aHasPercent)
{
  aHasPercent = PR_FALSE;
  aPercent = 0.0f;
  nsCSSValue val;
  if (mColorFuncDepth >= 16) {
    return PR_FALSE;
  }
  ++mColorFuncDepth;
  PRBool ok = ParseColor(aErrorCode, val);
  --mColorFuncDepth;
  if (!ok) {
    return PR_FALSE;
  }
  if (val.GetUnit() == eCSSUnit_Color) {
    aColor = val.GetColorValue();
  } else if (val.GetUnit() == eCSSUnit_String) {
    nsAutoString s;
    if (!NS_ColorNameToRGB(val.GetStringValue(s), &aColor)) {
      return PR_FALSE;
    }
  } else {
    return PR_FALSE;
  }
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Percentage == mToken.mType) {
    aPercent = mToken.mNumber;
    aHasPercent = PR_TRUE;
    return PR_TRUE;
  }
  UngetToken();
  return PR_TRUE;
}

/* RetroZilla (card 166): color-mix(in srgb, <color> <p1>?, <color> <p2>?).
   Interpolates in sRGB with premultiplied alpha, per CSS Color 5. */
PRBool CSSParserImpl::ParseColorMix(nsresult& aErrorCode, nsCSSValue& aValue)
{
  if (mColorFuncDepth >= 16) {
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, '(', PR_FALSE)) {
    return PR_FALSE;
  }
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Ident != mToken.mType ||
      !mToken.mIdent.LowerCaseEqualsLiteral("in")) {
    UngetToken();
    return PR_FALSE;
  }
  if (!GetToken(aErrorCode, PR_TRUE)) {
    return PR_FALSE;
  }
  if (eCSSToken_Ident != mToken.mType ||
      !mToken.mIdent.LowerCaseEqualsLiteral("srgb")) {
    UngetToken();
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, ',', PR_TRUE)) {
    return PR_FALSE;
  }
  nscolor c1, c2;
  float p1 = 0.0f, p2 = 0.0f;
  PRBool has1 = PR_FALSE, has2 = PR_FALSE;
  if (!ParseColorMixArg(aErrorCode, c1, p1, has1)) {
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, ',', PR_TRUE)) {
    return PR_FALSE;
  }
  if (!ParseColorMixArg(aErrorCode, c2, p2, has2)) {
    return PR_FALSE;
  }
  if (!ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
    return PR_FALSE;
  }
  if (!has1 && !has2) {
    p1 = 0.5f;
    p2 = 0.5f;
  } else if (!has1) {
    p1 = 1.0f - p2;
  } else if (!has2) {
    p2 = 1.0f - p1;
  }
  double total = (double)p1 + (double)p2;
  if (total <= 0.0) {
    p1 = 0.5f;
    p2 = 0.5f;
    total = 1.0;
  }
  double w1 = (double)p1 / total;
  double w2 = (double)p2 / total;
  double a1 = NS_GET_A(c1) / 255.0;
  double a2 = NS_GET_A(c2) / 255.0;
  double ao = a1 * w1 + a2 * w2;
  double r, g, b;
  if (ao > 0.0) {
    r = (NS_GET_R(c1) / 255.0 * a1 * w1 + NS_GET_R(c2) / 255.0 * a2 * w2) / ao;
    g = (NS_GET_G(c1) / 255.0 * a1 * w1 + NS_GET_G(c2) / 255.0 * a2 * w2) / ao;
    b = (NS_GET_B(c1) / 255.0 * a1 * w1 + NS_GET_B(c2) / 255.0 * a2 * w2) / ao;
  } else {
    r = g = b = 0.0;
  }
  PRUint8 r8 = (PRUint8)(r * 255.0 + 0.5);
  PRUint8 g8 = (PRUint8)(g * 255.0 + 0.5);
  PRUint8 b8 = (PRUint8)(b * 255.0 + 0.5);
  PRUint8 a8 = (PRUint8)(ao * 255.0 + 0.5);
  aValue.SetColorValue(NS_RGBA(r8, g8, b8, a8));
  return PR_TRUE;
}

// aType will be set if we have already parsed other color components
// in this color spec
PRBool CSSParserImpl::ParseColorComponent(nsresult& aErrorCode,
                                          PRUint8& aComponent,
                                          PRInt32& aType,
                                          char aStop)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorComponentEOF);
    return PR_FALSE;
  }
  float value;
  nsCSSToken* tk = &mToken;
  switch (tk->mType) {
  case eCSSToken_Number:
    switch (aType) {
      case COLOR_TYPE_UNKNOWN:
        aType = COLOR_TYPE_INTEGERS;
        break;
      case COLOR_TYPE_INTEGERS:
        break;
      case COLOR_TYPE_PERCENTAGES:
        REPORT_UNEXPECTED_TOKEN(PEExpectedPercent);
        UngetToken();
        return PR_FALSE;
      default:
        NS_NOTREACHED("Someone forgot to add the new color component type in here");
    }

    if (!mToken.mIntegerValid && aStop != 0) {
      REPORT_UNEXPECTED_TOKEN(PEExpectedInt);
      UngetToken();
      return PR_FALSE;
    }
    value = tk->mNumber;
    break;
  case eCSSToken_Percentage:
    switch (aType) {
      case COLOR_TYPE_UNKNOWN:
        aType = COLOR_TYPE_PERCENTAGES;
        break;
      case COLOR_TYPE_INTEGERS:
        REPORT_UNEXPECTED_TOKEN(PEExpectedInt);
        UngetToken();
        return PR_FALSE;
      case COLOR_TYPE_PERCENTAGES:
        break;
      default:
        NS_NOTREACHED("Someone forgot to add the new color component type in here");
    }
    value = tk->mNumber * 255.0f;
    break;
  default:
    REPORT_UNEXPECTED_TOKEN(PEColorBadRGBContents);
    UngetToken();
    return PR_FALSE;
  }
  if (aStop == 0 || ExpectSymbol(aErrorCode, aStop, PR_TRUE)) {
    if (value < 0.0f) value = 0.0f;
    if (value > 255.0f) value = 255.0f;
    aComponent = (PRUint8) value;
    return PR_TRUE;
  }
  const PRUnichar stopString[] = { PRUnichar(aStop), PRUnichar(0) };
  const PRUnichar *params[] = {
    nsnull,
    stopString
  };
  REPORT_UNEXPECTED_TOKEN_P(PEColorComponentBadTerm, params);
  return PR_FALSE;
}


PRBool CSSParserImpl::ParseHSLColor(nsresult& aErrorCode, nscolor& aColor,
                                    char aStop)
{
  float h, s, l;
  if (!ExpectSymbol(aErrorCode, '(', PR_FALSE)) {
    NS_ERROR("How did this get to be a function token?");
    return PR_FALSE;
  }

  // Get the hue
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorHueEOF);
    return PR_FALSE;
  }
  if (mToken.mType != eCSSToken_Number &&
      mToken.mType != eCSSToken_Percentage) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedNumber);
    UngetToken();
    return PR_FALSE;
  }
  h = mToken.mNumber;
  h /= 360.0f;
  // hue values are wraparound
  h = h - floor(h);
  
  PRBool commaSep = ExpectSymbol(aErrorCode, ',', PR_TRUE);
  
  // Get the saturation
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorSaturationEOF);
    return PR_FALSE;
  }
  if (mToken.mType != eCSSToken_Percentage) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedPercent);
    UngetToken();
    return PR_FALSE;
  }
  s = mToken.mNumber;
  if (s < 0.0f) s = 0.0f;
  if (s > 1.0f) s = 1.0f;
  
  if (commaSep && !ExpectSymbol(aErrorCode, ',', PR_TRUE)) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedComma);
    return PR_FALSE;
  }

  // Get the lightness
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorLightnessEOF);
    return PR_FALSE;
  }
  if (mToken.mType != eCSSToken_Percentage) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedPercent);
    UngetToken();
    return PR_FALSE;
  }
  l = mToken.mNumber;
  if (l < 0.0f) l = 0.0f;
  if (l > 1.0f) l = 1.0f;
        
  if (commaSep) {
    if (ExpectSymbol(aErrorCode, aStop, PR_TRUE)) {
      aColor = NS_HSL2RGB(h, s, l);
      return PR_TRUE;
    }
  } else {
    if (aStop == ')' && ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
      aColor = NS_HSL2RGB(h, s, l);
      return PR_TRUE;
    }
    if (ExpectSymbol(aErrorCode, '/', PR_TRUE)) {
      if (aStop == ',') {
        aColor = NS_HSL2RGB(h, s, l);
        return PR_TRUE;
      }
      PRUint8 a = 255;
      if (ParseColorOpacity(aErrorCode, a)) {
        nscolor rgb = NS_HSL2RGB(h, s, l);
        aColor = NS_RGBA(NS_GET_R(rgb), NS_GET_G(rgb), NS_GET_B(rgb), a);
        return PR_TRUE;
      }
      return PR_FALSE;
    }
  }
  
  const PRUnichar stopString[] = { PRUnichar(aStop), PRUnichar(0) };
  const PRUnichar *params[] = {
    nsnull,
    stopString
  };
  REPORT_UNEXPECTED_TOKEN_P(PEColorComponentBadTerm, params);
  return PR_FALSE;
}
 
 
PRBool CSSParserImpl::ParseColorOpacity(nsresult& aErrorCode, PRUint8& aOpacity)
{
  if (!GetToken(aErrorCode, PR_TRUE)) {
    REPORT_UNEXPECTED_EOF(PEColorOpacityEOF);
    return PR_FALSE;
  }

  if (mToken.mType != eCSSToken_Number &&
      mToken.mType != eCSSToken_Percentage) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedNumber);
    UngetToken();
    return PR_FALSE;
  }

  PRInt32 value = NSToIntRound(mToken.mNumber*255);

  if (!ExpectSymbol(aErrorCode, ')', PR_TRUE)) {
    REPORT_UNEXPECTED_TOKEN(PEExpectedCloseParen);
    return PR_FALSE;
  }
  
  if (value < 0) value = 0;
  if (value > 255) value = 255;
  aOpacity = (PRUint8)value;

  return PR_TRUE;
}

