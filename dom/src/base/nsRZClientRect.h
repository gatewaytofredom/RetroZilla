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

/* RetroZilla (card 103): simple immutable ClientRect implementation. */

#ifndef nsRZClientRect_h__
#define nsRZClientRect_h__

#include "nsIDOMClientRect.h"
#include "nsCOMPtr.h"
#include "nsIClassInfo.h"

class nsRZClientRect : public nsIDOMClientRect
{
public:
  NS_DECL_ISUPPORTS
  NS_DECL_NSIDOMCLIENTRECT
  NS_DECL_NSICLASSINFO

  nsRZClientRect(double aX, double aY, double aW, double aH);
  virtual ~nsRZClientRect() {}

protected:
  double mX, mY, mW, mH;
};

nsresult NS_NewRZClientRect(nsIDOMClientRect** aResult,
                            double aX, double aY, double aW, double aH);

#endif /* nsRZClientRect_h__ */
