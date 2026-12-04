/* RetroZilla (card 042): Symbol shim, @@iterator protocol, for..of loops */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/*
 * NB: in xpcshell the script global is not the object passed to
 * JS_InitStandardClasses, so the Symbol global is not visible there
 * (it is installed correctly in the browser).  Symbol-specific checks
 * are guarded; for..of checks run everywhere (arrays/strings use the
 * array-like fallback when @@iterator is not visible).
 */
var hasSymbol = (typeof Symbol !== 'undefined');
if (!hasSymbol)
  print('SKIP: Symbol global not visible in this shell (expected in xpcshell)');

/* Symbol basics (shim: unique objects, not a primitive tag) */
if (hasSymbol) {
  var s1 = Symbol('a'), s2 = Symbol('a'), s3 = Symbol();
  check('Symbol() unique', s1 !== s2 && s2 !== s3);
  check('Symbol toString', String(s1) === 'Symbol(a)');
  check('Symbol.for shared', Symbol.for('k') === Symbol.for('k'));
  check('Symbol.for distinct', Symbol.for('k') !== Symbol.for('j'));
  check('Symbol.keyFor', Symbol.keyFor(Symbol.for('k')) === 'k');
  check('Symbol.iterator well-known', Symbol.iterator === '@@iterator');
}

/* for..of over arrays */
var sum = 0;
for (var v of [1, 2, 3, 4]) { sum += v; }
check('for-of array sum', sum === 10);

var keys = [];
for (var k of ['a', 'b', 'c']) { keys.push(k); }
check('for-of array values', keys.join(',') === 'a,b,c');

/* for..of over string */
var chars = [];
for (var c of 'hey') { chars.push(c); }
check('for-of string chars', chars.join('') === 'hey');

/* for..of over array-like (arguments) via fallback */
function argSum() {
  var t = 0;
  for (var x of arguments) { t += x; }
  return t;
}
check('for-of arguments fallback', argSum(5, 6, 7) === 18);

/* for..of over custom iterable with @@iterator */
var custom = {
  items: [10, 20, 30],
  '@@iterator': function() {
    var self = this, i = 0;
    return { next: function() {
      if (i < self.items.length) { var v = self.items[i++]; return { value: v, done: false }; }
      return { value: undefined, done: true };
    } };
  }
};
var csum = 0;
for (var cv of custom) { csum += cv; }
check('for-of custom @@iterator', csum === 60);

/* for..of with existing variable (no var) */
var acc = '';
var ch;
for (ch of 'xy') { acc += ch; }
check('for-of assignment target', acc === 'xy');

/* break and continue inside for-of */
var seen = [];
for (var n of [1, 2, 3, 4, 5]) {
  if (n === 2) continue;
  if (n === 5) break;
  seen.push(n);
}
check('for-of break/continue', seen.join(',') === '1,3,4');

/* for-of over object with length (array-like plain object) */
var arrLike = { length: 3, 0: 'p', 1: 'q', 2: 'r' };
var got = [];
for (var e of arrLike) { got.push(e); }
check('for-of array-like object', got.join(',') === 'p,q,r');

/* nested for-of */
var pairs = [];
for (var a of [1, 2]) {
  for (var b of [7, 8]) { pairs.push(a + '' + b); }
}
check('nested for-of', pairs.join(',') === '17,18,27,28');

/* for-of inside function */
function collect(list) {
  var out = [];
  for (var item of list) { out.push(item * 2); }
  return out;
}
check('for-of in function', collect([1, 2, 3]).join(',') === '2,4,6');

/* @@iterator used directly (needs Array.prototype.@@iterator visible) */
var arrIterFn = [9, 8]['@@iterator'];
if (typeof arrIterFn === 'function') {
  var it = arrIterFn.call([9, 8]);
  var first = it.next();
  check('manual iterator next', first.value === 9 && first.done === false);
  check('manual iterator done', it.next().value === 8 && it.next().done === true);
} else {
  print('SKIP: Array.prototype["@@iterator"] not visible in this shell (expected in xpcshell)');
}

if (failures) { throw failures + ' FAILURES'; }
print('ALL SYMBOL/FOR-OF TESTS DONE');
