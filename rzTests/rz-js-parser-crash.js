/* RetroZilla (card 106): parser crash in js_PopStatement.
   for (let x of ...) leaked the lexical-scope JSStmtInfo on tc->topStmt;
   later js_PopStatement calls dereferenced the dead stack frame (SIGSEGV)
   and the loop variable was not bound (ReferenceError). */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* the loop variable must be bound inside the loop (was ReferenceError) */
function sumOf(xs) {
  var sum = 0;
  for (let x of xs) { sum += x; }
  return sum;
}
check('for-let-of binds loop var', sumOf([1,2,3]) === 6);

/* statements after the loop must parse and pop cleanly (was SIGSEGV in
   js_PopStatement via FunctionBody <- FunctionDefEx on real sites) */
function afterLoop() {
  for (let x of [10, 20]) { }
  return 42;
}
check('statement after for-let-of', afterLoop() === 42);

/* same shape nested in an arrow body (one reported path went through
   ArrowFunctionEx) */
function arrowCase() {
  var g = () => { for (let x of [1, 2]) { } return 7; };
  return g();
}
check('for-let-of inside arrow body', arrowCase() === 7);

/* let with multiple bindings */
function multiLet() {
  var out = [];
  for (let a of [1, 2]) { out.push(a * 10); }
  return out.join(',');
}
check('for-let-of multiple iterations', multiLet() === '10,20');

/* var for-of still works */
function varOf() {
  var sum = 0;
  for (var x of [4, 5]) { sum += x; }
  return sum;
}
check('for-var-of intact', varOf() === 9);

if (failures) { throw failures + ' failure(s)'; }
print('ALL PASS');
