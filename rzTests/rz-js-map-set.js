/* RetroZilla (card 043): ES6-style Map and Set collections.
 * NB: like Symbol/JSON (cards 042/036), Map/Set are installed by
 * JS_InitStandardClasses on the browser global, which is not the xpcshell
 * script global; the native assertions therefore run in the browser
 * (see rz-js-map-set smoke usage) and are guarded here. */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

if (typeof Map === 'undefined' || typeof Set === 'undefined') {
  print('SKIP: Map/Set not visible in this shell (expected in xpcshell; installed on the browser global)');
  print('ALL MAP/SET TESTS DONE (SKIPPED)');
} else {

/* Map basics */
var m = new Map();
check('map size 0', m.size === 0);
m.set('a', 1);
m.set('b', 2);
check('map size 2', m.size === 2);
check('map get', m.get('a') === 1 && m.get('b') === 2);
check('map get missing', m.get('zzz') === undefined);
check('map has', m.has('a') && !m.has('zzz'));
m.set('a', 99);
check('map overwrite keeps size', m.size === 2 && m.get('a') === 99);
check('map set returns map', m.set('c', 3) === m);

/* SameValueZero: NaN keys, +0/-0, object identity, string content */
var nanMap = new Map();
nanMap.set(NaN, 'nan');
check('NaN key', nanMap.get(NaN) === 'nan' && nanMap.has(NaN));
nanMap.set(0, 'zero');
check('+0/-0 same key', (nanMap.set(-0, 'neg'), nanMap.get(0) === 'neg' && nanMap.size === 2));
var o1 = {}, o2 = {};
nanMap.set(o1, 'obj1');
check('object identity', nanMap.get(o1) === 'obj1' && !nanMap.has(o2));
nanMap.set('key', 'str');
check('string key', nanMap.get('key') === 'str');

/* delete and clear */
check('map delete', m.delete('b') === true && !m.has('b') && m.size === 2);
check('map delete missing', m.delete('nope') === false);
m.clear();
check('map clear', m.size === 0 && !m.has('a'));

/* insertion-order iteration via for..of (uses @@iterator -> entries) */
var m2 = new Map();
m2.set('x', 10); m2.set('y', 20); m2.set('z', 30);
var order = [];
for (var e of m2) { order.push(e[0] + '=' + e[1]); }
check('map for-of entries order', order.join(',') === 'x=10,y=20,z=30');

var ks = [];
var kit = m2.keys();
var kr;
while (!(kr = kit.next()).done) { ks.push(kr.value); }
check('map keys() order', ks.join(',') === 'x,y,z');

var vs = [];
var vit = m2.values();
var vr;
while (!(vr = vit.next()).done) { vs.push(vr.value); }
check('map values() order', vs.join(',') === '10,20,30');

/* forEach */
var fe = [];
m2.forEach(function (v, k, map) { fe.push(k + ':' + v); });
check('map forEach', fe.join(',') === 'x:10,y:20,z:30');

/* constructor from array of pairs */
var m3 = new Map([['p', 1], ['q', 2]]);
check('map from pairs', m3.size === 2 && m3.get('p') === 1 && m3.get('q') === 2);

/* Set basics */
var s = new Set();
s.add(1); s.add(2); s.add(1);
check('set dedup', s.size === 2);
check('set has', s.has(1) && !s.has(3));
s.add(NaN);
check('set NaN', s.has(NaN) && s.size === 3);
var so = {};
s.add(so);
check('set object identity', s.has(so) && s.size === 4);
check('set add returns set', s.add(9) === s);
check('set delete', s.delete(2) === true && !s.has(2) && s.size === 4);
s.clear();
check('set clear', s.size === 0);

var s2 = new Set([5, 6, 7, 5]);
var sorder = [];
for (var sv of s2) { sorder.push(sv); }
check('set for-of order', sorder.join(',') === '5,6,7');

var sfe = [];
s2.forEach(function (v) { sfe.push(v * 2); });
check('set forEach', sfe.join(',') === '10,12,14');

if (failures) { throw failures + ' FAILURES'; }
print('ALL MAP/SET TESTS DONE');
}
