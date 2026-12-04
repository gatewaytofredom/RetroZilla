/* RetroZilla (card 044): WeakMap / WeakSet.
 * NB: like Map/Set (card 043), WeakMap/WeakSet are installed by
 * JS_InitStandardClasses on the browser global, which is not the xpcshell
 * script global; assertions are guarded here and run in the browser. */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

if (typeof WeakMap === 'undefined' || typeof WeakSet === 'undefined') {
  print('SKIP: WeakMap/WeakSet not visible in this shell (expected in xpcshell; installed on the browser global)');
  print('ALL WEAKMAP/WEAKSET TESTS DONE (SKIPPED)');
} else {

var wm = new WeakMap();
var k1 = {}, k2 = {};
check('wm set returns map', wm.set(k1, 'one') === wm);
wm.set(k2, { tag: 'two' });
check('wm get', wm.get(k1) === 'one' && wm.get(k2).tag === 'two');
check('wm has', wm.has(k1) && !wm.has({}));
check('wm get missing', wm.get({}) === undefined);
check('wm delete', wm.delete(k1) === true && !wm.has(k1));
check('wm delete missing', wm.delete(k1) === false);

var threw = false;
try { wm.set('str', 1); } catch (e) { threw = true; }
check('wm rejects primitive key', threw);

/* value kept alive while key alive, reclaimed after key death + gc() */
var wm2 = new WeakMap();
(function () {
  var k = {};
  wm2.set(k, { big: new Array(1000) });
  check('wm2 has inside', wm2.has(k));
})();
if (typeof gc === 'function') { gc(); gc(); }
/* after the IIFE, k is unreachable; a GC should have dropped the entry.
   We cannot observe the entry directly, but has() on a fresh probe must
   stay false and the map must remain usable. */
var probe = {};
check('wm2 usable after gc', wm2.set(probe, 1) === wm2 && wm2.get(probe) === 1);

var ws = new WeakSet();
var o1 = {}, o2 = {};
check('ws add returns set', ws.add(o1) === ws);
ws.add(o2); ws.add(o1);
check('ws has', ws.has(o1) && ws.has(o2) && !ws.has({}));
check('ws delete', ws.delete(o1) === true && !ws.has(o1));
var threw2 = false;
try { ws.add(42); } catch (e) { threw2 = true; }
check('ws rejects primitive', threw2);

if (failures) { throw failures + ' FAILURES'; }
print('ALL WEAKMAP/WEAKSET TESTS DONE');
}
