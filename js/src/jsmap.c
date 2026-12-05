/* RetroZilla (card 043): ES6-style Map and Set collections.
   Strict C89: all declarations at the top of a block, no // comments. */

#include "jsstddef.h"
#include <stdlib.h>
#include <string.h>
#include "jstypes.h"
#include "jsutil.h"
#include "jsapi.h"
#include "jsatom.h"
#include "jscntxt.h"
#include "jsfun.h"
#include "jsobj.h"
#include "jsstr.h"
#include "jsarray.h"
#include "jsgc.h"
#include "jsmap.h"

static JSClass js_MapClass = {
    "Map",
    JSCLASS_HAS_RESERVED_SLOTS(1),
    JS_PropertyStub,   /* addProperty */
    JS_PropertyStub,   /* delProperty */
    JS_PropertyStub,   /* getProperty */
    JS_PropertyStub,   /* setProperty */
    JS_EnumerateStub,
    JS_ResolveStub,
    JS_ConvertStub,
    JS_FinalizeStub
};

static JSClass js_SetClass = {
    "Set",
    JSCLASS_HAS_RESERVED_SLOTS(1),
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_EnumerateStub,
    JS_ResolveStub,
    JS_ConvertStub,
    JS_FinalizeStub
};

/* SameValueZero equality for keys. */
static JSBool
same_value_zero(jsval a, jsval b)
{
    if (JSVAL_IS_NUMBER(a) && JSVAL_IS_NUMBER(b)) {
        jsdouble x, y;
        if (JSVAL_IS_INT(a))
            x = (jsdouble)JSVAL_TO_INT(a);
        else
            x = *JSVAL_TO_DOUBLE(a);
        if (JSVAL_IS_INT(b))
            y = (jsdouble)JSVAL_TO_INT(b);
        else
            y = *JSVAL_TO_DOUBLE(b);
        if (x != x && y != y)
            return JS_TRUE;     /* NaN equals NaN */
        return x == y;          /* +0 equals -0 */
    }
    if (JSVAL_IS_STRING(a) && JSVAL_IS_STRING(b)) {
        JSString *sa = JSVAL_TO_STRING(a);
        JSString *sb = JSVAL_TO_STRING(b);
        jsuint la = JS_GetStringLength(sa);
        if (la != JS_GetStringLength(sb))
            return JS_FALSE;
        return memcmp(JS_GetStringChars(sa), JS_GetStringChars(sb),
                      la * sizeof(jschar)) == 0;
    }
    if (JSVAL_IS_OBJECT(a) || JSVAL_IS_OBJECT(b))
        return JSVAL_IS_OBJECT(a) && JSVAL_IS_OBJECT(b) &&
               JSVAL_TO_OBJECT(a) == JSVAL_TO_OBJECT(b);
    return a == b;              /* ints, booleans, null, undefined */
}

/* Fetch the backing array of a Map/Set object, or NULL with an error. */
static JSObject *
get_store(JSContext *cx, JSObject *obj)
{
    jsval av;
    if (!JS_GetReservedSlot(cx, obj, 0, &av) || !JSVAL_IS_OBJECT(av)) {
        JS_ReportError(cx, "Map/Set method called on incompatible receiver");
        return NULL;
    }
    return JSVAL_TO_OBJECT(av);
}

/* Core Map set: returns JS_TRUE and stores into *rval (the map) on success. */
static JSBool
map_set(JSContext *cx, JSObject *obj, jsval key, jsval val)
{
    JSObject *arr;
    jsuint len, i;
    jsval k;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i += 2) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &k))
            return JS_FALSE;
        if (same_value_zero(k, key))
            return OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(i + 1)), &val);
    }
    if (!OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)len), &key))
        return JS_FALSE;
    return OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(len + 1)), &val);
}

static JSBool
map_set_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    if (!map_set(cx, obj, argc > 0 ? argv[0] : JSVAL_VOID,
                 argc > 1 ? argv[1] : JSVAL_VOID))
        return JS_FALSE;
    *rval = OBJECT_TO_JSVAL(obj);
    return JS_TRUE;
}

static JSBool
map_get_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    JSObject *arr;
    jsuint len, i;
    jsval k;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i += 2) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &k))
            return JS_FALSE;
        if (same_value_zero(k, argc > 0 ? argv[0] : JSVAL_VOID))
            return OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(i + 1)), rval);
    }
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

static JSBool
map_has_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    JSObject *arr;
    jsuint len, i;
    jsval k;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i += 2) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &k))
            return JS_FALSE;
        if (same_value_zero(k, argc > 0 ? argv[0] : JSVAL_VOID)) {
            *rval = JSVAL_TRUE;
            return JS_TRUE;
        }
    }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
map_delete_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                  jsval *rval)
{
    JSObject *arr;
    jsuint len, i, j;
    jsval k, v;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i += 2) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &k))
            return JS_FALSE;
        if (same_value_zero(k, argc > 0 ? argv[0] : JSVAL_VOID)) {
            /* shift remaining entries down, preserving insertion order */
            for (j = i; j + 2 < len; j++) {
                if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(j + 2)), &v))
                    return JS_FALSE;
                if (!OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)j), &v))
                    return JS_FALSE;
            }
            if (!JS_SetArrayLength(cx, arr, len - 2))
                return JS_FALSE;
            *rval = JSVAL_TRUE;
            return JS_TRUE;
        }
    }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
map_clear_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                 jsval *rval)
{
    JSObject *arr;
    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!JS_SetArrayLength(cx, arr, 0))
        return JS_FALSE;
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

static JSBool
map_size_getter(JSContext *cx, JSObject *obj, jsval id, jsval *vp)
{
    jsval *rval = vp;
    JSObject *arr;
    jsuint len;
    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    *rval = INT_TO_JSVAL((jsint)(len / 2));
    return JS_TRUE;
}

static JSBool
set_size_getter(JSContext *cx, JSObject *obj, jsval id, jsval *vp)
{
    jsval *rval = vp;
    JSObject *arr;
    jsuint len;
    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    *rval = INT_TO_JSVAL((jsint)len);
    return JS_TRUE;
}

static JSBool
map_forEach_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    JSObject *arr, *thisObj;
    jsval av, cb, thisv, k, v, args[3], r;
    jsuint len, i;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    cb = argc > 0 ? argv[0] : JSVAL_VOID;
    thisv = argc > 1 ? argv[1] : OBJECT_TO_JSVAL(obj);
    if (!JS_ValueToObject(cx, thisv, &thisObj))
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i += 2) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &k))
            return JS_FALSE;
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(i + 1)), &v))
            return JS_FALSE;
        args[0] = v;
        args[1] = k;
        args[2] = OBJECT_TO_JSVAL(obj);
        if (!JS_CallFunctionValue(cx, thisObj, cb, 3, args, &r))
            return JS_FALSE;
    }
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

static JSBool
set_forEach_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    JSObject *arr, *thisObj;
    jsval cb, thisv, v, args[3], r;
    jsuint len, i;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    cb = argc > 0 ? argv[0] : JSVAL_VOID;
    thisv = argc > 1 ? argv[1] : OBJECT_TO_JSVAL(obj);
    if (!JS_ValueToObject(cx, thisv, &thisObj))
        return JS_FALSE;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i++) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &v))
            return JS_FALSE;
        args[0] = v;
        args[1] = v;
        args[2] = OBJECT_TO_JSVAL(obj);
        if (!JS_CallFunctionValue(cx, thisObj, cb, 3, args, &r))
            return JS_FALSE;
    }
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

/* ---- iterators (kind: 0=entries, 1=keys, 2=values; pair: Map stores pairs) ---- */

static JSBool
coll_iter_next(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    jsval sv, iv, kv, pv;
    JSObject *arr, *res, *pairArr;
    jsid sId, iId, kId, pId, doneId, valueId;
    jsuint i, len, step;
    jsint kind;
    JSBool pair, ok;
    jsval donev, valuev, k, v;

    sId = ATOM_TO_JSID(js_Atomize(cx, "$store", 6, 0));
    iId = ATOM_TO_JSID(js_Atomize(cx, "$i", 2, 0));
    kId = ATOM_TO_JSID(js_Atomize(cx, "$kind", 5, 0));
    pId = ATOM_TO_JSID(js_Atomize(cx, "$pair", 5, 0));
    doneId = ATOM_TO_JSID(js_Atomize(cx, "done", 4, 0));
    valueId = ATOM_TO_JSID(js_Atomize(cx, "value", 5, 0));

    if (!OBJ_GET_PROPERTY(cx, obj, sId, &sv) ||
        !OBJ_GET_PROPERTY(cx, obj, iId, &iv) ||
        !OBJ_GET_PROPERTY(cx, obj, kId, &kv) ||
        !OBJ_GET_PROPERTY(cx, obj, pId, &pv))
        return JS_FALSE;
    arr = JSVAL_TO_OBJECT(sv);
    i = (jsuint)JSVAL_TO_INT(iv);
    kind = JSVAL_TO_INT(kv);
    pair = JSVAL_TO_BOOLEAN(pv);
    step = pair ? 2 : 1;

    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;

    res = js_NewObject(cx, &js_ObjectClass, NULL, NULL);
    if (!res)
        return JS_FALSE;
    if (i * step >= len) {
        donev = JSVAL_TRUE;
        valuev = JSVAL_VOID;
    } else {
        donev = JSVAL_FALSE;
        if (pair) {
            if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(i * 2)), &k))
                return JS_FALSE;
            if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(i * 2 + 1)), &v))
                return JS_FALSE;
            if (kind == 1) {
                valuev = k;
            } else if (kind == 2) {
                valuev = v;
            } else {
                pairArr = JS_NewArrayObject(cx, 0, NULL);
                if (!pairArr)
                    return JS_FALSE;
                if (!OBJ_SET_PROPERTY(cx, pairArr, INT_TO_JSID(0), &k) ||
                    !OBJ_SET_PROPERTY(cx, pairArr, INT_TO_JSID(1), &v))
                    return JS_FALSE;
                valuev = OBJECT_TO_JSVAL(pairArr);
            }
        } else {
            if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &v))
                return JS_FALSE;
            valuev = v;
        }
        iv = INT_TO_JSVAL((jsint)(i + 1));
        if (!OBJ_SET_PROPERTY(cx, obj, iId, &iv))
            return JS_FALSE;
    }
    ok = OBJ_DEFINE_PROPERTY(cx, res, doneId, donev, NULL, NULL, 0, NULL) &&
         OBJ_DEFINE_PROPERTY(cx, res, valueId, valuev, NULL, NULL, 0, NULL);
    if (!ok)
        return JS_FALSE;
    *rval = OBJECT_TO_JSVAL(res);
    return JS_TRUE;
}

static JSBool
make_iterator(JSContext *cx, JSObject *coll, jsint kind, JSBool pair,
              jsval *rval)
{
    JSObject *arr, *it;
    jsval sv, iv, kv, pv, thisv;
    jsid sId, iId, kId, pId, nextId;

    arr = get_store(cx, coll);
    if (!arr)
        return JS_FALSE;
    it = js_NewObject(cx, &js_ObjectClass, NULL, NULL);
    if (!it)
        return JS_FALSE;
    sId = ATOM_TO_JSID(js_Atomize(cx, "$store", 6, 0));
    iId = ATOM_TO_JSID(js_Atomize(cx, "$i", 2, 0));
    kId = ATOM_TO_JSID(js_Atomize(cx, "$kind", 5, 0));
    pId = ATOM_TO_JSID(js_Atomize(cx, "$pair", 5, 0));
    nextId = ATOM_TO_JSID(js_Atomize(cx, "next", 4, 0));
    sv = OBJECT_TO_JSVAL(arr);
    iv = INT_TO_JSVAL(0);
    kv = INT_TO_JSVAL(kind);
    pv = pair ? JSVAL_TRUE : JSVAL_FALSE;
    thisv = OBJECT_TO_JSVAL(coll);
    if (!OBJ_DEFINE_PROPERTY(cx, it, sId, sv, NULL, NULL, 0, NULL) ||
        !OBJ_DEFINE_PROPERTY(cx, it, iId, iv, NULL, NULL, 0, NULL) ||
        !OBJ_DEFINE_PROPERTY(cx, it, kId, kv, NULL, NULL, 0, NULL) ||
        !OBJ_DEFINE_PROPERTY(cx, it, pId, pv, NULL, NULL, 0, NULL))
        return JS_FALSE;
    if (!JS_DefineFunction(cx, it, "next", coll_iter_next, 0, 0))
        return JS_FALSE;
    *rval = OBJECT_TO_JSVAL(it);
    return JS_TRUE;
}

static JSBool
map_entries_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    return make_iterator(cx, obj, 0, JS_TRUE, rval);
}

static JSBool
map_keys_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                jsval *rval)
{
    return make_iterator(cx, obj, 1, JS_TRUE, rval);
}

static JSBool
map_values_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                  jsval *rval)
{
    return make_iterator(cx, obj, 2, JS_TRUE, rval);
}

/* Set methods */
static JSBool
set_add_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    JSObject *arr;
    jsval v, e;
    jsuint len, i;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    v = argc > 0 ? argv[0] : JSVAL_VOID;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i++) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &e))
            return JS_FALSE;
        if (same_value_zero(e, v)) {
            *rval = OBJECT_TO_JSVAL(obj);
            return JS_TRUE;
        }
    }
    if (!OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)len), &v))
        return JS_FALSE;
    *rval = OBJECT_TO_JSVAL(obj);
    return JS_TRUE;
}

static JSBool
set_has_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
               jsval *rval)
{
    JSObject *arr;
    jsval v, e;
    jsuint len, i;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    v = argc > 0 ? argv[0] : JSVAL_VOID;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i++) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &e))
            return JS_FALSE;
        if (same_value_zero(e, v)) {
            *rval = JSVAL_TRUE;
            return JS_TRUE;
        }
    }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
set_delete_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                  jsval *rval)
{
    JSObject *arr;
    jsval v, e;
    jsuint len, i, j;

    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    v = argc > 0 ? argv[0] : JSVAL_VOID;
    if (!js_GetLengthProperty(cx, arr, &len))
        return JS_FALSE;
    for (i = 0; i < len; i++) {
        if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)i), &e))
            return JS_FALSE;
        if (same_value_zero(e, v)) {
            for (j = i; j + 1 < len; j++) {
                if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)(j + 1)), &e))
                    return JS_FALSE;
                if (!OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)j), &e))
                    return JS_FALSE;
            }
            if (!JS_SetArrayLength(cx, arr, len - 1))
                return JS_FALSE;
            *rval = JSVAL_TRUE;
            return JS_TRUE;
        }
    }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
set_clear_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                 jsval *rval)
{
    JSObject *arr;
    arr = get_store(cx, obj);
    if (!arr)
        return JS_FALSE;
    if (!JS_SetArrayLength(cx, arr, 0))
        return JS_FALSE;
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

static JSBool
set_values_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                  jsval *rval)
{
    return make_iterator(cx, obj, 2, JS_FALSE, rval);
}

/* ---- constructors ---- */

static JSObject *
new_collection(JSContext *cx, JSClass *clasp, JSObject *obj)
{
    JSObject *m, *proto, *arr;
    jsval pv;

    if (OBJ_GET_CLASS(cx, obj) == clasp)
        return obj;
    proto = NULL;
    if (cx->fp && cx->fp->fun) {
        JSObject *fo = JS_GetFunctionObject(cx->fp->fun);
        if (fo && JS_GetProperty(cx, fo, "prototype", &pv) &&
            JSVAL_IS_OBJECT(pv))
            proto = JSVAL_TO_OBJECT(pv);
    }
    m = js_NewObject(cx, clasp, proto, NULL);
    if (!m)
        return NULL;
    arr = JS_NewArrayObject(cx, 0, NULL);
    if (!arr) {
        /* m is not rooted beyond this frame's stack; keep it simple */
        return NULL;
    }
    if (!JS_SetReservedSlot(cx, m, 0, OBJECT_TO_JSVAL(arr)))
        return NULL;
    return m;
}

static JSBool
map_constructor(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                jsval *rval)
{
    JSObject *m, *src;
    jsuint len, i;
    jsval pair, k, v;

    m = new_collection(cx, &js_MapClass, obj);
    if (!m)
        return JS_FALSE;
    /* optional initial iterable: array-like of [key, value] pairs */
    if (argc > 0 && JSVAL_IS_OBJECT(argv[0])) {
        src = JSVAL_TO_OBJECT(argv[0]);
        if (!js_GetLengthProperty(cx, src, &len))
            return JS_FALSE;
        for (i = 0; i < len; i++) {
            if (!OBJ_GET_PROPERTY(cx, src, INT_TO_JSID((jsint)i), &pair))
                return JS_FALSE;
            if (!JSVAL_IS_OBJECT(pair))
                continue;
            if (!OBJ_GET_PROPERTY(cx, JSVAL_TO_OBJECT(pair), INT_TO_JSID(0), &k))
                return JS_FALSE;
            if (!OBJ_GET_PROPERTY(cx, JSVAL_TO_OBJECT(pair), INT_TO_JSID(1), &v))
                return JS_FALSE;
            if (!map_set(cx, m, k, v))
                return JS_FALSE;
        }
    }
    *rval = OBJECT_TO_JSVAL(m);
    return JS_TRUE;
}

static JSBool
set_constructor(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                jsval *rval)
{
    JSObject *m, *src, *arr;
    jsval sv, e;
    jsuint len, i;

    m = new_collection(cx, &js_SetClass, obj);
    if (!m)
        return JS_FALSE;
    if (argc > 0 && JSVAL_IS_OBJECT(argv[0])) {
        src = JSVAL_TO_OBJECT(argv[0]);
        if (!js_GetLengthProperty(cx, src, &len))
            return JS_FALSE;
        if (!JS_GetReservedSlot(cx, m, 0, &sv) || !JSVAL_IS_OBJECT(sv))
            return JS_FALSE;
        arr = JSVAL_TO_OBJECT(sv);
        for (i = 0; i < len; i++) {
            jsuint alen, j;
            JSBool dup = JS_FALSE;
            if (!OBJ_GET_PROPERTY(cx, src, INT_TO_JSID((jsint)i), &e))
                return JS_FALSE;
            /* RetroZilla (card 108): Set(iterable) must dedup like Set.add */
            if (!js_GetLengthProperty(cx, arr, &alen))
                return JS_FALSE;
            for (j = 0; j < alen; j++) {
                jsval existing;
                if (!OBJ_GET_PROPERTY(cx, arr, INT_TO_JSID((jsint)j), &existing))
                    return JS_FALSE;
                if (same_value_zero(existing, e)) {
                    dup = JS_TRUE;
                    break;
                }
            }
            if (dup)
                continue;
            if (!OBJ_SET_PROPERTY(cx, arr, INT_TO_JSID((jsint)alen), &e))
                return JS_FALSE;
        }
    }
    *rval = OBJECT_TO_JSVAL(m);
    return JS_TRUE;
}

/* ---- RetroZilla (card 044): WeakMap / WeakSet with ephemeron-style GC ---- */

typedef struct WeakStore {
    jsval           *keys;      /* not traced: weak by omission */
    jsval           *vals;      /* marked only when the key is marked */
    uint32          count;
    uint32          cap;
    struct WeakStore *next;
} WeakStore;

static WeakStore *weakStoreList = NULL;

static JSClass js_WeakMapClass = {
    "WeakMap",
    JSCLASS_HAS_PRIVATE | JSCLASS_HAS_RESERVED_SLOTS(1),
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_EnumerateStub,
    JS_ResolveStub,
    JS_ConvertStub,
    NULL                /* finalize set below */
};

static JSClass js_WeakSetClass = {
    "WeakSet",
    JSCLASS_HAS_PRIVATE | JSCLASS_HAS_RESERVED_SLOTS(1),
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_PropertyStub,
    JS_EnumerateStub,
    JS_ResolveStub,
    JS_ConvertStub,
    NULL
};

static void
weak_store_finalize(JSContext *cx, JSObject *obj)
{
    WeakStore *ws, **pp;
    ws = (WeakStore *) JS_GetPrivate(cx, obj);
    if (!ws)
        return;
    JS_SetPrivate(cx, obj, NULL);
    for (pp = &weakStoreList; *pp; pp = &(*pp)->next) {
        if (*pp == ws) {
            *pp = ws->next;
            break;
        }
    }
    if (ws->keys)
        JS_free(cx, ws->keys);
    if (ws->vals)
        JS_free(cx, ws->vals);
    JS_free(cx, ws);
}

static WeakStore *
weak_store_get(JSContext *cx, JSObject *obj)
{
    WeakStore *ws;
    ws = (WeakStore *) JS_GetPrivate(cx, obj);
    if (!ws) {
        JS_ReportError(cx, "WeakMap/WeakSet method called on incompatible receiver");
        return NULL;
    }
    return ws;
}

static JSBool
weak_store_ensure(JSContext *cx, WeakStore *ws)
{
    if (ws->count == ws->cap) {
        uint32 ncap = ws->cap ? ws->cap * 2 : 8;
        jsval *nk = (jsval *) JS_realloc(cx, ws->keys, ncap * sizeof(jsval));
        jsval *nv;
        if (!nk)
            return JS_FALSE;
        ws->keys = nk;
        nv = (jsval *) JS_realloc(cx, ws->vals, ncap * sizeof(jsval));
        if (!nv)
            return JS_FALSE;
        ws->vals = nv;
        ws->cap = ncap;
    }
    return JS_TRUE;
}

/* Called from js_GC (jsgc.c) after the mark phase, before sweep:
   fixpoint-mark values of entries whose keys are marked, then drop
   entries whose keys are dead. */
void
js_WeakCollectionsGC(JSContext *cx)
{
    WeakStore *ws;
    for (ws = weakStoreList; ws; ws = ws->next) {
        uint32 i, n;
        int changed;
        /* Ephemeron fixpoint: a live key keeps its value alive; a value may
           in turn keep its key alive, so iterate until stable. */
        do {
            changed = 0;
            for (i = 0; i < ws->count; i++) {
                jsval k = ws->keys[i];
                jsval v = ws->vals[i];
                if (JSVAL_IS_OBJECT(k) && JSVAL_IS_GCTHING(v)) {
                    uint8 *kflags = js_GetGCThingFlags(JSVAL_TO_GCTHING(k));
                    if (kflags && (*kflags & GCF_MARK)) {
                        uint8 *vflags = js_GetGCThingFlags(JSVAL_TO_GCTHING(v));
                        if (vflags && !(*vflags & GCF_MARK)) {
                            js_MarkGCThing(cx, JSVAL_TO_GCTHING(v));
                            changed = 1;
                        }
                    }
                }
            }
        } while (changed);
        /* Drop entries whose keys died. */
        n = 0;
        for (i = 0; i < ws->count; i++) {
            jsval k = ws->keys[i];
            if (JSVAL_IS_OBJECT(k)) {
                uint8 *kflags = js_GetGCThingFlags(JSVAL_TO_GCTHING(k));
                if (kflags && !(*kflags & GCF_MARK))
                    continue;       /* dead key: drop the entry */
            }
            ws->keys[n] = ws->keys[i];
            ws->vals[n] = ws->vals[i];
            n++;
        }
        ws->count = n;
    }
}

static JSBool
weakmap_set_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    WeakStore *ws;
    jsval key, val;
    uint32 i;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    key = argc > 0 ? argv[0] : JSVAL_VOID;
    val = argc > 1 ? argv[1] : JSVAL_VOID;
    if (!JSVAL_IS_OBJECT(key)) {
        JS_ReportError(cx, "WeakMap key must be an object");
        return JS_FALSE;
    }
    for (i = 0; i < ws->count; i++) {
        if (ws->keys[i] == key) {
            ws->vals[i] = val;
            *rval = OBJECT_TO_JSVAL(obj);
            return JS_TRUE;
        }
    }
    if (!weak_store_ensure(cx, ws))
        return JS_FALSE;
    ws->keys[ws->count] = key;
    ws->vals[ws->count] = val;
    ws->count++;
    *rval = OBJECT_TO_JSVAL(obj);
    return JS_TRUE;
}

static JSBool
weakmap_get_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    WeakStore *ws;
    uint32 i;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    if (argc > 0)
        for (i = 0; i < ws->count; i++)
            if (ws->keys[i] == argv[0]) {
                *rval = ws->vals[i];
                return JS_TRUE;
            }
    *rval = JSVAL_VOID;
    return JS_TRUE;
}

static JSBool
weakmap_has_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    WeakStore *ws;
    uint32 i;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    if (argc > 0)
        for (i = 0; i < ws->count; i++)
            if (ws->keys[i] == argv[0]) {
                *rval = JSVAL_TRUE;
                return JS_TRUE;
            }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
weakmap_delete_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                      jsval *rval)
{
    WeakStore *ws;
    uint32 i, j;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    if (argc > 0)
        for (i = 0; i < ws->count; i++)
            if (ws->keys[i] == argv[0]) {
                for (j = i; j + 1 < ws->count; j++) {
                    ws->keys[j] = ws->keys[j + 1];
                    ws->vals[j] = ws->vals[j + 1];
                }
                ws->count--;
                *rval = JSVAL_TRUE;
                return JS_TRUE;
            }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
weakset_add_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    WeakStore *ws;
    jsval key;
    uint32 i;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    key = argc > 0 ? argv[0] : JSVAL_VOID;
    if (!JSVAL_IS_OBJECT(key)) {
        JS_ReportError(cx, "WeakSet value must be an object");
        return JS_FALSE;
    }
    for (i = 0; i < ws->count; i++)
        if (ws->keys[i] == key) {
            *rval = OBJECT_TO_JSVAL(obj);
            return JS_TRUE;
        }
    if (!weak_store_ensure(cx, ws))
        return JS_FALSE;
    ws->keys[ws->count] = key;
    ws->vals[ws->count] = JSVAL_VOID;
    ws->count++;
    *rval = OBJECT_TO_JSVAL(obj);
    return JS_TRUE;
}

static JSBool
weakset_has_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                   jsval *rval)
{
    WeakStore *ws;
    uint32 i;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    if (argc > 0)
        for (i = 0; i < ws->count; i++)
            if (ws->keys[i] == argv[0]) {
                *rval = JSVAL_TRUE;
                return JS_TRUE;
            }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
weakset_delete_native(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                      jsval *rval)
{
    WeakStore *ws;
    uint32 i, j;
    ws = weak_store_get(cx, obj);
    if (!ws)
        return JS_FALSE;
    if (argc > 0)
        for (i = 0; i < ws->count; i++)
            if (ws->keys[i] == argv[0]) {
                for (j = i; j + 1 < ws->count; j++) {
                    ws->keys[j] = ws->keys[j + 1];
                    ws->vals[j] = ws->vals[j + 1];
                }
                ws->count--;
                *rval = JSVAL_TRUE;
                return JS_TRUE;
            }
    *rval = JSVAL_FALSE;
    return JS_TRUE;
}

static JSBool
weak_constructor(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                 jsval *rval, JSClass *clasp)
{
    JSObject *m, *proto;
    WeakStore *ws;
    jsval pv;
    if (OBJ_GET_CLASS(cx, obj) == clasp && JS_GetPrivate(cx, obj))
        m = obj;
    else {
        proto = NULL;
        if (cx->fp && cx->fp->fun) {
            JSObject *fo = JS_GetFunctionObject(cx->fp->fun);
            if (fo && JS_GetProperty(cx, fo, "prototype", &pv) &&
                JSVAL_IS_OBJECT(pv))
                proto = JSVAL_TO_OBJECT(pv);
        }
        m = js_NewObject(cx, clasp, proto, NULL);
        if (!m)
            return JS_FALSE;
    }
    if (!JS_GetPrivate(cx, m)) {
        ws = (WeakStore *) JS_malloc(cx, sizeof(WeakStore));
        if (!ws)
            return JS_FALSE;
        ws->keys = NULL;
        ws->vals = NULL;
        ws->count = 0;
        ws->cap = 0;
        ws->next = weakStoreList;
        weakStoreList = ws;
        if (!JS_SetPrivate(cx, m, ws))
            return JS_FALSE;
    }
    *rval = OBJECT_TO_JSVAL(m);
    return JS_TRUE;
}

static JSBool
weakmap_constructor(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                    jsval *rval)
{
    return weak_constructor(cx, obj, argc, argv, rval, &js_WeakMapClass);
}

static JSBool
weakset_constructor(JSContext *cx, JSObject *obj, uintN argc, jsval *argv,
                    jsval *rval)
{
    return weak_constructor(cx, obj, argc, argv, rval, &js_WeakSetClass);
}

/* ---- registration ---- */

JSBool
js_InitMapSetClass(JSContext *cx, JSObject *obj)
{
    JSFunction *mapFn, *setFn, *entriesFn, *weakFn;
    JSObject *mapProto, *setProto, *weakProto;
    jsval pv, fv;
    jsid itId, sizeId;

    js_WeakMapClass.finalize = weak_store_finalize;
    js_WeakSetClass.finalize = weak_store_finalize;

    mapFn = JS_DefineFunction(cx, obj, "Map", map_constructor, 0, 0);
    if (!mapFn)
        return JS_FALSE;
    setFn = JS_DefineFunction(cx, obj, "Set", set_constructor, 0, 0);
    if (!setFn)
        return JS_FALSE;
    weakFn = JS_DefineFunction(cx, obj, "WeakMap", weakmap_constructor, 0, 0);
    if (!weakFn)
        return JS_FALSE;
    if (!JS_DefineFunction(cx, obj, "WeakSet", weakset_constructor, 0, 0))
        return JS_FALSE;

    if (!JS_GetProperty(cx, JS_GetFunctionObject(mapFn), "prototype", &pv) ||
        !JSVAL_IS_OBJECT(pv))
        return JS_FALSE;
    mapProto = JSVAL_TO_OBJECT(pv);
    if (!JS_GetProperty(cx, JS_GetFunctionObject(setFn), "prototype", &pv) ||
        !JSVAL_IS_OBJECT(pv))
        return JS_FALSE;
    setProto = JSVAL_TO_OBJECT(pv);

    itId = ATOM_TO_JSID(js_Atomize(cx, "@@iterator", 10, 0));
    sizeId = ATOM_TO_JSID(js_Atomize(cx, "size", 4, 0));

    /* Map.prototype methods */
    if (!JS_DefineFunction(cx, mapProto, "set", map_set_native, 2, 0) ||
        !JS_DefineFunction(cx, mapProto, "get", map_get_native, 1, 0) ||
        !JS_DefineFunction(cx, mapProto, "has", map_has_native, 1, 0) ||
        !JS_DefineFunction(cx, mapProto, "delete", map_delete_native, 1, 0) ||
        !JS_DefineFunction(cx, mapProto, "clear", map_clear_native, 0, 0) ||
        !JS_DefineFunction(cx, mapProto, "forEach", map_forEach_native, 1, 0) ||
        !JS_DefineFunction(cx, mapProto, "keys", map_keys_native, 0, 0) ||
        !JS_DefineFunction(cx, mapProto, "values", map_values_native, 0, 0))
        return JS_FALSE;
    entriesFn = JS_DefineFunction(cx, mapProto, "entries", map_entries_native, 0, 0);
    if (!entriesFn)
        return JS_FALSE;
    /* Map.prototype["@@iterator"] === Map.prototype.entries */
    fv = OBJECT_TO_JSVAL(JS_GetFunctionObject(entriesFn));
    if (!OBJ_DEFINE_PROPERTY(cx, mapProto, itId, fv, NULL, NULL, 0, NULL))
        return JS_FALSE;
    /* Map.prototype.size accessor */
    if (!OBJ_DEFINE_PROPERTY(cx, mapProto, sizeId, JSVAL_VOID,
                             map_size_getter, NULL, 0, NULL))
        return JS_FALSE;

    /* Set.prototype methods */
    if (!JS_DefineFunction(cx, setProto, "add", set_add_native, 1, 0) ||
        !JS_DefineFunction(cx, setProto, "has", set_has_native, 1, 0) ||
        !JS_DefineFunction(cx, setProto, "delete", set_delete_native, 1, 0) ||
        !JS_DefineFunction(cx, setProto, "clear", set_clear_native, 0, 0) ||
        !JS_DefineFunction(cx, setProto, "forEach", set_forEach_native, 1, 0))
        return JS_FALSE;
    entriesFn = JS_DefineFunction(cx, setProto, "values", set_values_native, 0, 0);
    if (!entriesFn)
        return JS_FALSE;
    /* Set.prototype["@@iterator"] === Set.prototype.values */
    fv = OBJECT_TO_JSVAL(JS_GetFunctionObject(entriesFn));
    if (!OBJ_DEFINE_PROPERTY(cx, setProto, itId, fv, NULL, NULL, 0, NULL))
        return JS_FALSE;
    if (!OBJ_DEFINE_PROPERTY(cx, setProto, sizeId, JSVAL_VOID,
                             set_size_getter, NULL, 0, NULL))
        return JS_FALSE;

    /* WeakMap.prototype */
    if (!JS_GetProperty(cx, JS_GetFunctionObject(weakFn), "prototype", &pv) ||
        !JSVAL_IS_OBJECT(pv))
        return JS_FALSE;
    weakProto = JSVAL_TO_OBJECT(pv);
    if (!JS_DefineFunction(cx, weakProto, "set", weakmap_set_native, 2, 0) ||
        !JS_DefineFunction(cx, weakProto, "get", weakmap_get_native, 1, 0) ||
        !JS_DefineFunction(cx, weakProto, "has", weakmap_has_native, 1, 0) ||
        !JS_DefineFunction(cx, weakProto, "delete", weakmap_delete_native, 1, 0))
        return JS_FALSE;

    /* WeakSet.prototype */
    if (!JS_GetProperty(cx, obj, "WeakSet", &pv) || !JSVAL_IS_OBJECT(pv))
        return JS_FALSE;
    if (!JS_GetProperty(cx, JSVAL_TO_OBJECT(pv), "prototype", &fv) ||
        !JSVAL_IS_OBJECT(fv))
        return JS_FALSE;
    weakProto = JSVAL_TO_OBJECT(fv);
    if (!JS_DefineFunction(cx, weakProto, "add", weakset_add_native, 1, 0) ||
        !JS_DefineFunction(cx, weakProto, "has", weakset_has_native, 1, 0) ||
        !JS_DefineFunction(cx, weakProto, "delete", weakset_delete_native, 1, 0))
        return JS_FALSE;
    return JS_TRUE;
}
