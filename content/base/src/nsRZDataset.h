/* RetroZilla (card 098): native backing object for HTMLElement.dataset.
   A plain JS object with a custom JSClass whose property hooks map
   camelCase property names to data-* attributes, so arbitrary reads AND
   writes (e.g. dataset.newProp = '42') work, which plain JS 1.7 cannot
   do without ES5 Proxy. */
#ifndef nsRZDataset_h__
#define nsRZDataset_h__

#include "nsISupports.h"
#include "nsCOMPtr.h"
#include "jsapi.h"

class nsIContent;

/* Define window.__rzMakeDataset(element) on the given global object. */
nsresult RZDefineDatasetFactory(JSContext* aCx, JSObject* aGlobal);

#endif /* nsRZDataset_h__ */
