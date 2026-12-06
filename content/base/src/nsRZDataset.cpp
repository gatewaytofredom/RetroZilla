/* RetroZilla (card 098): native backing object for HTMLElement.dataset. */
#include "nsRZDataset.h"
#include "nsIContent.h"
#include "nsIAtom.h"
#include "nsIXPConnect.h"
#include "nsString.h"
#include "nsContentUtils.h"
#include "nsIXPConnect.h"

class nsRZDataset
{
public:
  nsRZDataset(nsIContent* aElement) : mElement(aElement) {}
  nsCOMPtr<nsIContent> mElement;
};

/* camelCase property name -> data-kebab-case attribute name. */
static void
RZDatasetPropToAttr(const nsAString& aProp, nsAString& aAttr)
{
  nsCAutoString prop;
  prop.Assign(NS_ConvertUTF16toUTF8(aProp));
  nsCAutoString attr("data-");
  PRUint32 i, len = prop.Length();
  for (i = 0; i < len; i++) {
    char c = prop[i];
    if (c >= 'A' && c <= 'Z') {
      attr.Append('-');
      c = c - 'A' + 'a';
    }
    attr.Append(c);
  }
  aAttr = NS_ConvertUTF8toUTF16(attr);
}

static nsRZDataset*
RZDatasetFromObject(JSContext* aCx, JSObject* aObj)
{
  return static_cast<nsRZDataset*>(JS_GetPrivate(aCx, aObj));
}

static JSBool
RZDatasetGetProperty(JSContext* aCx, JSObject* aObj, jsval aId, jsval* aVp)
{
  if (!JSVAL_IS_STRING(aId)) {
    return JS_TRUE;
  }
  nsRZDataset* ds = RZDatasetFromObject(aCx, aObj);
  if (!ds || !ds->mElement) {
    return JS_TRUE;
  }
  nsAutoString prop(NS_REINTERPRET_CAST(const PRUnichar*,
                    JS_GetStringChars(JSVAL_TO_STRING(aId))));
  nsAutoString attr;
  RZDatasetPropToAttr(prop, attr);
  nsCOMPtr<nsIAtom> atom = do_GetAtom(attr);
  if (!ds->mElement->HasAttr(kNameSpaceID_None, atom)) {
    return JS_TRUE; /* leave undefined */
  }
  nsAutoString val;
  ds->mElement->GetAttr(kNameSpaceID_None, atom, val);
  JSString* s = JS_NewStringCopyZ(aCx, NS_ConvertUTF16toUTF8(val).get());
  if (!s) {
    return JS_FALSE;
  }
  *aVp = STRING_TO_JSVAL(s);
  return JS_TRUE;
}

static JSBool
RZDatasetAddProperty(JSContext* aCx, JSObject* aObj, jsval aId, jsval* aVp)
{
  nsRZDataset* ds = RZDatasetFromObject(aCx, aObj);
  if (!ds || !ds->mElement || !JSVAL_IS_STRING(aId)) {
    return JS_TRUE;
  }
  nsAutoString prop(NS_REINTERPRET_CAST(const PRUnichar*,
                    JS_GetStringChars(JSVAL_TO_STRING(aId))));
  nsAutoString attr;
  RZDatasetPropToAttr(prop, attr);
  nsCOMPtr<nsIAtom> atom = do_GetAtom(attr);
  JSString* vs = JS_ValueToString(aCx, *aVp);
  if (!vs) {
    return JS_FALSE;
  }
  nsAutoString val(NS_REINTERPRET_CAST(const PRUnichar*,
                   JS_GetStringChars(vs)));
  ds->mElement->SetAttr(kNameSpaceID_None, atom, val, PR_TRUE);
  return JS_TRUE;
}

static JSBool
RZDatasetDelProperty(JSContext* aCx, JSObject* aObj, jsval aId, jsval* aVp)
{
  nsRZDataset* ds = RZDatasetFromObject(aCx, aObj);
  if (!ds || !ds->mElement || !JSVAL_IS_STRING(aId)) {
    return JS_TRUE;
  }
  nsAutoString prop(NS_REINTERPRET_CAST(const PRUnichar*,
                    JS_GetStringChars(JSVAL_TO_STRING(aId))));
  nsAutoString attr;
  RZDatasetPropToAttr(prop, attr);
  nsCOMPtr<nsIAtom> atom = do_GetAtom(attr);
  ds->mElement->UnsetAttr(kNameSpaceID_None, atom, PR_TRUE);
  *aVp = JSVAL_TRUE;
  return JS_TRUE;
}

static void
RZDatasetFinalize(JSContext* aCx, JSObject* aObj)
{
  delete RZDatasetFromObject(aCx, aObj);
  JS_SetPrivate(aCx, aObj, nsnull);
}

static JSClass sRZDatasetClass = {
  "RZDataset",
  JSCLASS_HAS_PRIVATE,
  RZDatasetAddProperty, /* addProperty: dataset.newProp = x writes the attr */
  RZDatasetDelProperty,
  RZDatasetGetProperty, /* getProperty */
  RZDatasetAddProperty, /* setProperty */
  JS_EnumerateStub,
  JS_ResolveStub,    /* resolve */
  JS_ConvertStub,
  RZDatasetFinalize
};

static JSBool
RZMakeDataset(JSContext* aCx, JSObject* aObj, PRUint32 aArgc, jsval* aArgv,
              jsval* aRval)
{
  if (aArgc < 1 || !JSVAL_IS_OBJECT(aArgv[0])) {
    return JS_TRUE;
  }
  /* For a wrapped native the JS private slot holds the
     nsIXPConnectWrappedNative. */
  nsCOMPtr<nsIXPConnectWrappedNative> wn =
    do_QueryInterface(static_cast<nsISupports*>(
                        JS_GetPrivate(aCx, JSVAL_TO_OBJECT(aArgv[0]))));
  if (!wn) {
    return JS_TRUE;
  }
  nsCOMPtr<nsIContent> content = do_QueryInterface(wn->Native());
  if (!content) {
    return JS_TRUE;
  }
  JSObject* dsobj = JS_NewObject(aCx, &sRZDatasetClass, nsnull, aObj);
  if (!dsobj) {
    return JS_FALSE;
  }
  JS_SetPrivate(aCx, dsobj, new nsRZDataset(content));
  *aRval = OBJECT_TO_JSVAL(dsobj);
  return JS_TRUE;
}

nsresult
RZDefineDatasetFactory(JSContext* aCx, JSObject* aGlobal)
{
  JSFunction* fn = JS_DefineFunction(aCx, aGlobal, "__rzMakeDataset",
                                     RZMakeDataset, 1, 0);
  return fn ? NS_OK : NS_ERROR_FAILURE;
}
