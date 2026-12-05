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
 * The Original Code is RetroZilla (Gecko 1.8.1 fork).
 *
 * ***** END LICENSE BLOCK ***** */

#include "nsRZClientRect.h"
#include "nsDOMClassInfo.h"
#include "nsContentUtils.h"

NS_INTERFACE_MAP_BEGIN(nsRZClientRect)
  NS_INTERFACE_MAP_ENTRY(nsIDOMClientRect)
  NS_INTERFACE_MAP_ENTRY_AMBIGUOUS(nsISupports, nsIDOMClientRect)
  NS_INTERFACE_MAP_ENTRY_CONTENT_CLASSINFO(RZClientRect)
NS_INTERFACE_MAP_END

NS_IMPL_ADDREF(nsRZClientRect)
NS_IMPL_RELEASE(nsRZClientRect)

nsRZClientRect::nsRZClientRect(double aX, double aY, double aW, double aH)
  : mX(aX), mY(aY), mW(aW), mH(aH)
{
}

NS_IMETHODIMP nsRZClientRect::GetX(double* aX) { *aX = mX; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetY(double* aY) { *aY = mY; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetWidth(double* aW) { *aW = mW; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetHeight(double* aH) { *aH = mH; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetTop(double* aTop) { *aTop = mY; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetRight(double* aRight) { *aRight = mX + mW; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetBottom(double* aBottom) { *aBottom = mY + mH; return NS_OK; }
NS_IMETHODIMP nsRZClientRect::GetLeft(double* aLeft) { *aLeft = mX; return NS_OK; }

nsresult
NS_NewRZClientRect(nsIDOMClientRect** aResult, double aX, double aY,
                   double aW, double aH)
{
  NS_ENSURE_ARG_POINTER(aResult);
  nsRZClientRect* rect = new nsRZClientRect(aX, aY, aW, aH);
  if (!rect)
    return NS_ERROR_OUT_OF_MEMORY;
  NS_ADDREF(*aResult = rect);
  return NS_OK;
}
