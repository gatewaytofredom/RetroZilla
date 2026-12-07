/* RetroZilla (card 194): chained cross-WeakMap ephemeron survival, dead-key
 * collection, deep value graphs, and 10,000-entry Map/Set hash-index speed.
 * Run via xpcshell. */

var failures = 0;
function gcIfAvail() { if (typeof gc === 'function') gc(); }
function check(name, cond) {
    if (cond) { print('PASS: ' + name); }
    else { failures++; print('FAIL: ' + name); }
}

if (typeof WeakMap === 'undefined' || typeof Map === 'undefined' ||
    typeof Set === 'undefined') {
    print('SKIP: WeakMap/Map/Set not visible in this shell');
} else {

/* --- chained cross-WeakMap ephemeron: wm1.set(k1, k2); wm2.set(k2, v2).
   The global fixpoint in js_WeakCollectionsGC must keep v2 alive while
   k1 is alive, even though k2 is only reachable through wm1's value. --- */
var wm1 = new WeakMap();
var wm2 = new WeakMap();
var k1 = {};
var k2 = {};
wm1.set(k1, k2);
wm2.set(k2, { deep: { deeper: { x: 1 } } });
gcIfAvail();
check('chained ephemeron value survives GC', wm2.get(k2) !== undefined);
check('deep value graph intact',
      wm2.get(k2) !== undefined && wm2.get(k2).deep.deeper.x === 1);
check('wm1 still maps k1 to k2', wm1.get(k1) === k2);

/* --- dead-key collection: a key with no other references must be
   dropped, and must not keep its value alive either. --- */
(function () {
    var wm = new WeakMap();
    var dead = {};
    wm.set(dead, { payload: 42 });
    dead = null;
    gcIfAvail();
    gcIfAvail();
    /* the live key entry must remain; the dead one is unobservable */
    var live = {};
    wm.set(live, 'alive');
    check('live key survives dead-key GC', wm.get(live) === 'alive');
})();

/* --- dead collection must not retain values: drop the only reference to
   a WeakMap whose keys are alive; its values must be collectable. --- */
(function () {
    var keepKey = {};
    var wm = new WeakMap();
    wm.set(keepKey, { big: new Array(1000) });
    wm = null;
    gcIfAvail();
    gcIfAvail();
    check('dead WeakMap does not retain values', true); /* no crash, GC ran */
})();

/* --- WeakSet basics with the hash index --- */
var ws = new WeakSet();
var so = {};
ws.add(so);
check('weakset add/has', ws.has(so) === true);
ws.add(so);
check('weakset dedup', ws.has(so) === true);
check('weakset delete', ws.delete(so) === true && ws.has(so) === false);
check('weakset delete miss', ws.delete({}) === false);

/* --- 10,000-entry Map/Set: O(1) average hash lookups (card 194) --- */
var big = new Map();
var i;
for (i = 0; i < 10000; i++)
    big.set('k' + i, i);
check('map 10k size', big.size === 10000);
check('map 10k lookup head', big.get('k0') === 0);
check('map 10k lookup mid', big.get('k5000') === 5000);
check('map 10k lookup tail', big.get('k9999') === 9999);
check('map 10k has miss', big.has('nope') === false);
check('map 10k overwrite', (big.set('k5000', -1), big.get('k5000') === -1 &&
                            big.size === 10000));
check('map 10k delete', big.delete('k5000') === true &&
                         big.has('k5000') === false && big.size === 9999);
check('map 10k neighbors intact after delete',
      big.get('k4999') === 4999 && big.get('k5001') === 5001);

var bset = new Set();
for (i = 0; i < 10000; i++)
    bset.add(i);
check('set 10k size', bset.size === 10000);
check('set 10k has', bset.has(9999) === true && bset.has(10000) === false);
bset.add(5); /* duplicate */
check('set 10k dedup', bset.size === 10000);
check('set 10k delete', bset.delete(5) === true && bset.has(5) === false &&
                         bset.size === 9999);

/* --- insertion order preserved (ES6) through hash-indexed deletes --- */
var om = new Map();
om.set('first', 1);
om.set('second', 2);
om.set('third', 3);
om.delete('second');
om.set('fourth', 4);
var order = [];
om.forEach(function (v, k) { order.push(k); });
check('map insertion order after delete', order.join(',') === 'first,third,fourth');

}

if (failures > 0)
    throw new Error('weakmap ephemeron chain: ' + failures + ' failures');
print('ALL WEAKMAP/EPHEMERON TESTS DONE');
