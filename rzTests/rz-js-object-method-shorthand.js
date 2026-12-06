/* RetroZilla (card 159): ES6 object literal method shorthand --
   { foo(a, b) {} }, { 123(x) {} }, { "a-b"() {} }, { async f() {} },
   { *g() {} }, and reserved words as method names. */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* 1. identifier key */
var o1 = { foo(a, b) { return a + b; } };
check('ident method', typeof o1.foo === 'function' && o1.foo(2, 3) === 5);

/* 2. numeric key */
var o2 = { 123(x) { return x * 2; } };
check('numeric method', typeof o2[123] === 'function' && o2[123](21) === 42);

/* 3. string key */
var o3 = { "a-b"(x) { return x + '!'; } };
check('string method', o3["a-b"]("hey") === "hey!");

/* 4. reserved words as method names */
var o4 = {
  default() { return 'd'; },
  delete() { return 'del'; },
  catch() { return 'c'; }
};
check('reserved default', o4.default() === 'd');
check('reserved delete', o4["delete"]() === 'del');
check('reserved catch', o4["catch"]() === 'c');

/* 5. methods mixed with normal properties, shorthand and spread */
var b = 99;
var base = { x: 10 };
var o5 = {
  a: 1,
  b,
  ...base,
  twice(v) { return v * 2; }
};
check('mixed props', o5.a === 1 && o5.b === 99 && o5.x === 10 && o5.twice(4) === 8);

/* 6. generator method */
var o6 = { *iter() { yield 1; yield 2; yield 3; } };
var it = o6.iter();
check('gen method is iterator',
      it.next().value === 1 && it.next().value === 2 &&
      it.next().value === 3 && it.next().done === true);

/* 7. plain "async" is still a normal property name / shorthand / method */
var async = 3;
var o7 = { async: 5, async2: async };
check('async as plain prop', o7.async === 5);
check('async shorthand', o7.async2 === 3);
var o7b = { async() { return 'am'; } };
check('method named async', o7b.async() === 'am');

/* 8. existing getters/setters keep working next to methods */
var o8 = { _v: 11, get x() { return this._v; }, set x(v) { this._v = v; },
           inc() { return ++this._v; } };
check('getter', o8.x === 11);
o8.x = 20;
check('setter', o8._v === 20);
check('method with this', o8.inc() === 21 && o8.x === 21);

/* 9. async method with await */
var o9 = { async load() { return await Promise.resolve(7); } };

/* 10. async generator method parses (async function* semantics are the
       same as for async function declarations in this engine) */
var o10 = { async *agen() { yield await Promise.resolve(1); yield 2; } };
check('async gen method parses', typeof o10.agen === 'function');

if (failures > 0)
  throw new Error('sync failures: ' + failures);

o9.load().then(function (v) {
  check('async method await', v === 7);
  if (failures > 0)
    throw new Error('async failures: ' + failures);
  print('ALL_PASS_159_METHOD_SHORTHAND');
});
