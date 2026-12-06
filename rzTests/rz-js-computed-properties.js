/* RetroZilla (card 160): ES6 computed property names --
   { [expr]: val }, { [expr]() {} } (composing with card 159 method
   shorthand), { get [k]() {} } / { set [k](v) {} }, mixed with object
   spread, and class bodies (class C { [sym]() {} static [key]() {} }). */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* 1. basic computed property { [key]: val } */
var k = 'a';
var o1 = { [k]: 1 };
check('basic computed prop', o1.a === 1 && o1['a'] === 1);

/* 2. computed key expressions, including numeric results */
var o2 = { ['x' + 1]: 'x1', [2]: 'two', [1 + 1]: 'two-again' };
check('string-concat key', o2.x1 === 'x1');
check('numeric key', o2[2] === 'two-again' && o2['2'] === 'two-again');

/* 3. evaluation order: keys and values evaluate left to right */
var orderLog = [];
function trace(tag, v) { orderLog.push(tag); return v; }
var o3 = {
  [trace('k1', 'p')]: trace('v1', 1),
  plain: trace('v2', 2),
  [trace('k2', 'q')]() { return trace('v3', 3); }
};
check('evaluation order',
      orderLog.join(',') === 'k1,v1,v2,k2' && o3.p === 1 && o3.plain === 2 &&
      o3.q() === 3);

/* 4. computed concise method composing with card 159 shorthand */
var mk = 'meth';
var o4 = { [mk](a, b) { return a + b; } };
check('computed method', typeof o4.meth === 'function' && o4.meth(2, 3) === 5);

/* 5. computed generator method { *[k]() {} } */
var gk = 'gen';
var o5 = { *[gk]() { yield 1; yield 2; } };
var git = o5.gen();
check('computed generator method',
      git.next().value === 1 && git.next().value === 2 && git.next().done === true);

/* 6. mixed with object spread and shorthand: { ...obj, [k1]: v1, [k2]() {} } */
var base = { spread: 10 };
var k1 = 'dyn', k2 = 'dynMeth';
var o6 = { ...base, [k1]: 20, [k2]() { return 30; }, own: 40 };
check('spread + computed mix',
      o6.spread === 10 && o6.dyn === 20 && o6.dynMeth() === 30 && o6.own === 40);

/* 7. computed getters/setters { get [k]() {} set [k](v) {} } */
var ak = 'acc';
var o7 = {
  _v: 5,
  get [ak]() { return this._v; },
  set [ak](v) { this._v = v * 2; }
};
o7.acc = 21;
check('computed getter/setter', o7.acc === 42 && o7._v === 42);

/* 8. Symbol keys: { [Symbol.iterator]() {} } */
var o8 = { [Symbol.iterator]() { return 'iter!'; } };
check('Symbol.iterator computed method',
      typeof o8[Symbol.iterator] === 'function' && o8[Symbol.iterator]() === 'iter!');

/* 9. plain 'get'/'set' properties still work next to computed keys */
var o9 = { get: 1, set: 2, [k]: 3 };
check('get/set as plain props', o9.get === 1 && o9.set === 2 && o9.a === 3);

/* 10. legacy named accessors still work */
var o10 = { _x: 9, get x() { return this._x; }, set x(v) { this._x = v; } };
o10.x = 10;
check('legacy named accessor', o10.x === 10);

/* 11. class computed method, instance and static */
var ck = 'cm';
var sk = 'sm';
class C11 {
  [ck]() { return 'inst'; }
  static [sk]() { return 'stat'; }
  plain() { return 'plain'; }
}
var c11 = new C11();
check('class computed instance method', c11.cm() === 'inst');
check('class computed static method', C11.sm() === 'stat');
check('class plain method still works', c11.plain() === 'plain');

/* 12. class computed Symbol key */
class C12 { [Symbol.iterator]() { return 'sym'; } }
var c12 = new C12();
check('class Symbol.iterator method', c12[Symbol.iterator]() === 'sym');

/* 13. class computed string-literal key and computed accessor */
var ak2 = 'acc2';
class C13 {
  ['m' + '1']() { return 'm1'; }
  get [ak2]() { return 'G'; }
  set [ak2](v) { this._saved = v; }
}
var c13 = new C13();
c13.acc2 = 7;
check('class computed string method', c13.m1() === 'm1');
check('class computed accessor', c13.acc2 === 'G' && c13._saved === 7);

/* 14. errors are still syntax errors */
function throwsSyntax(src) {
  try { eval(src); return false; }
  catch (e) { return e instanceof SyntaxError; }
}
check('{[k]} shorthand is SyntaxError', throwsSyntax('var k="z"; var o={[k]};'));
check('{get [k]: 1} is SyntaxError', throwsSyntax('var k="z"; var o={get [k]: 1};'));

if (failures > 0)
  throw new Error('failures: ' + failures);
print('ALL_PASS_160_COMPUTED_PROPERTIES');
