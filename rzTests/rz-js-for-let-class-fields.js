/* RetroZilla (card 197): ES6 per-iteration for-let closure bindings and
   ES2022 public class fields (instance + static, incl. derived classes
   initializing fields immediately after super()). */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* ---- 1. per-iteration for-let bindings ---- */
var fns = [];
for (let i = 0; i < 5; i++) fns.push(function () { return i; });
var vals = fns.map(function (f) { return f(); });
check('for-let closures capture per-iteration values [0,1,2,3,4]',
      vals.join(',') === '0,1,2,3,4');

var afns = [];
for (let i = 0; i < 3; i++) afns.push(() => i);
check('for-let arrow closures per-iteration',
      afns.map(function (f) { return f(); }).join(',') === '0,1,2');

var mfns = [];
for (let a = 0, b = 100; a < 3; a++, b--) mfns.push(function () { return a + ':' + b; });
check('multi-binding for-let head per-iteration',
      mfns.map(function (f) { return f(); }).join(',') === '0:100,1:99,2:98');

var s = 0;
for (let j = 0; j < 10; j++) s += j;
check('non-capturing for-let loop still sums', s === 45);

var nested = [];
for (let i = 0; i < 3; i++) {
  for (let k = 0; k < 2; k++) nested.push(function () { return i * 10 + k; });
}
check('nested capturing for-let loops',
      nested.map(function (f) { return f(); }).join(',') === '0,1,10,11,20,21');

/* ---- 2. public class fields ---- */
class A { x = 1; static y = 2; }
var a = new A();
check('instance field initialized', a.x === 1);
check('static field initialized', A.y === 2);
check('static field not on prototype', typeof A.prototype.y === 'undefined');

class B { x = 5; }
class C extends B {
  z = 9;
  constructor() { super(); this.w = this.z + 1; }
}
var c = new C();
check('derived class inherits base field', c.x === 5);
check('derived field initialized after super()', c.z === 9);
check('ctor body sees field value (post-super order)', c.w === 10);

class D { n; m = 40 + 2; }
var d = new D();
check('field without initializer is undefined', d.n === undefined);
check('field initializer expression evaluated', d.m === 42);

class E { static s = 7; static t; }
check('static field with initializer', E.s === 7);
check('static field without initializer is undefined', E.t === undefined);

var key = 'dyn';
class F { [key] = 42; "str" = 43; }
var f = new F();
check('computed instance field', f.dyn === 42);
check('string-keyed instance field', f.str === 43);

class G { a = 1; b = this.a + 1; }
check('field initializers run in declaration order', new G().b === 2);

class H { static [key] = 99; }
check('computed static field', H.dyn === 99);

/* existing class behavior stays intact */
class P {
  constructor(v) { this.v = v; }
  get() { return this.v; }
  static make(v) { return new P(v); }
}
check('class methods still work', new P(11).get() === 11);
check('class static methods still work', P.make(12).get() === 12);

if (failures) print('FAILURES: ' + failures);
