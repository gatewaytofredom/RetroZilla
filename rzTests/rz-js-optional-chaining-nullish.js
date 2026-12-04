/* RetroZilla (card 048): optional chaining, nullish coalescing, catch {} */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* ?? */
check('null ?? 1 == 1', (null ?? 1) === 1);
check('undefined ?? 2 == 2', (undefined ?? 2) === 2);
check('0 ?? 3 == 0', (0 ?? 3) === 0);
check('"" ?? "x" == ""', ("" ?? "x") === "");
check('false ?? true == false', (false ?? true) === false);
var rhsCalls = 0;
function rhs() { rhsCalls++; return 42; }
check('lazy rhs when lhs set', (5 ?? rhs()) === 5 && rhsCalls === 0);
check('rhs evaluated when lhs null', (null ?? rhs()) === 42 && rhsCalls === 1);

/* ?. */
var obj = { a: { b: 7 }, arr: [10, 20], fn: function(x) { return x * 2; } };
var nil = null;
check('a?.b', obj.a?.b === 7);
check('null?.b undefined', nil?.b === undefined);
var undef;
check('undef?.b undefined', undef?.b === undefined);
check('a?.[k]', obj.arr?.[1] === 20);
check('null?.[0]', nil?.[0] === undefined);
check('fn?.()', obj.fn?.(21) === 42);
check('null?.()', nil?.() === undefined);
check('chain a?.b.c short-circuits', nil?.b.c === undefined);
check('chain a?.b.c works', obj.a?.b === 7 && (obj.a?.b ?? -1) === 7);
var sideEffect = 0;
function se() { sideEffect++; return null; }
check('?. evaluates base once', se()?.x === undefined && sideEffect === 1);

/* ternary with float after ? still works */
check('ternary float', (true ? .5 : 1) === 0.5);
check('ternary float 2', (false ? .5 : 2) === 2);

/* catch {} without binding */
var caught = false;
try { throw new Error('x'); } catch { caught = true; }
check('catch {} parses and runs', caught === true);
var caught2 = false;
try { throw 1; } catch (e) { caught2 = (e === 1); }
check('??= assigns when null', (function(){ var a=null; a ??= 5; return a === 5; })());
check('??= keeps when set', (function(){ var a=1; a ??= 5; return a === 1; })());
check('??= keeps falsy 0', (function(){ var a=0; a ??= 5; return a === 0; })());
check('??= string rhs', (function(){ var a=null; a ??= "x"; return a === "x"; })());
check('||= assigns when falsy', (function(){ var a=0; a ||= 7; return a === 7; })());
check('||= keeps when truthy', (function(){ var a=3; a ||= 7; return a === 3; })());
check('&&= assigns when truthy', (function(){ var a=1; a &&= 9; return a === 9; })());
check('&&= keeps when falsy', (function(){ var a=null; a &&= 9; return a === null; })());
check('??= on property', (function(){ var o={x:null}; o.x ??= 4; return o.x === 4; })());
check('catch (e) still works', caught2 === true);

if (failures === 0) { print('ALL OPTIONAL-CHAINING/NULLISH TESTS PASSED'); }
else { print(failures + ' FAILURES'); throw new Error('failures: ' + failures); }
