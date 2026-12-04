/* RetroZilla (card 046): ES6 generator functions (function*, yield) with
   IteratorResult {value, done}, .next(arg), .return(v), .throw(e). */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* basic yield sequence with IteratorResult */
function* g() { yield 1; yield 2; yield 3; }
var it = g();
check('gen object', typeof it === 'object' && typeof it.next === 'function');
var r = it.next();
check('next1', r.value === 1 && r.done === false);
check('next2', it.next().value === 2);
check('next3', it.next().value === 3);
r = it.next();
check('done', r.done === true);
check('stays done', it.next().done === true);

/* yield expression receives the next() argument */
function* send() { var a = yield 1; var b = yield a + 1; return b; }
var s = send();
s.next();
check('send value', s.next(10).value === 11);

/* .return(v) runs finally and completes */
var finallyRan = false;
function* fin() { try { yield 1; yield 2; } finally { finallyRan = true; } }
var f = fin();
f.next();
r = f.return(42);
check('return result', r.value === 42 && r.done === true);
check('finally on return', finallyRan === true);
check('closed after return', f.next().done === true);

/* .throw(e) propagates into the generator */
function* th() { yield 1; yield 2; }
var t = th();
t.next();
var caught = null;
try { t.throw(new Error('bang')); } catch (e) { caught = e; }
check('throw propagates', caught !== null && caught.message === 'bang');
check('closed after throw', t.next().done === true);

/* .throw caught inside generator */
function* catches() { try { yield 1; } catch (e) { yield 'caught:' + e.message; } yield 'end'; }
var c = catches();
c.next();
check('throw caught', c.throw(new Error('x')).value === 'caught:x');
check('resume after catch', c.next().value === 'end');

/* for..of over a generator (uses @@iterator) */
function* seq() { yield 'a'; yield 'b'; yield 'c'; }
var acc = [];
for (var v of seq()) { acc.push(v); }
check('for-of generator', acc.join('') === 'abc');

/* generator inside generator via for-of */
function* inner() { yield 2; yield 3; }
function* outer() { yield 1; for (var x of inner()) { yield x * 10; } yield 4; }
var o = [];
for (var v2 of outer()) { o.push(v2); }
check('nested generators', o.join(',') === '1,20,30,4');

/* generator with arguments and locals preserved across yields */
function* summer(n) {
  var total = 0;
  for (var i = 1; i <= n; i++) { total += i; yield total; }
}
var sm = summer(4);
var last;
while (!(last = sm.next()).done) { }
check('locals across yields', last.done === true);
var sm2 = summer(4), vals = [];
var rr;
while (!(rr = sm2.next()).done) { vals.push(rr.value); }
check('running totals', vals.join(',') === '1,3,6,10');

/* anonymous generator expression */
var anon = function* () { yield 7; };
check('anon generator', anon().next().value === 7);

if (failures) { throw failures + ' FAILURES'; }
print('ALL GENERATOR TESTS DONE');
