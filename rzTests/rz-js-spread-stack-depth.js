/* RetroZilla (card 143): regression test for jsopcode.tbl spread stack-depth
   underflow (JSOP_SPREADINIT / JSOP_SPREADPROP / JSOP_APPENDINIT) and
   TOK_OPTCHAIN multi-arg call emission in jsemit.c. */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

function add3(a, b, c) {
  return (a || 0) + (b || 0) + (c || 0);
}

function add5(a, b, c, d, e) {
  return (a || 0) + (b || 0) + (c || 0) + (d || 0) + (e || 0);
}

function wrapPair(x, y) {
  return add3(x, y, 1) * 2;
}

/* 1. Many post-spread elements inside a nested function (drove cg->stackDepth
   negative when JSOP_SPREADINIT / JSOP_APPENDINIT had nuses=2). */
function manyPostSpread(seed) {
  var base = [seed, seed + 1];
  var out = [...base, 10, 20, 30, 40, 50, 60, add3(1, 2, 3), add5(1, 2, 3, 4, 5), wrapPair(4, 5)];
  return out;
}
check('many post-spread elements with inline calls',
      manyPostSpread(1).join(',') === '1,2,10,20,30,40,50,60,6,15,20');

/* 2. Missing-arg inline calls inside array spread (exercises inline_call
   missing-arg stack adjustment right after spread ops). */
function spreadWithMissingArgCalls(a, b) {
  return [...a, add5(1), add5(1, 2), ...b, add5(1, 2, 3), add3(7), wrapPair(2, 3)];
}
check('spread with missing-arg inline calls',
      spreadWithMissingArgCalls([9], [8]).join(',') === '9,1,3,8,6,7,12');

/* 3. Deeply nested array spreads with function calls at every level. */
function deepNestedArraySpread(n) {
  function inner(k) {
    return [
      ...[k, k + 1],
      [
        ...[k + 2, add3(k, 1, 2)],
        [
          ...[k + 3],
          add5(k, 1, 2, 3, 4),
          ...[wrapPair(k, k + 1), k + 4]
        ],
        add3(k, 10, 20)
      ],
      add5(1, 2, 3, 4, k)
    ];
  }
  return inner(n);
}
(function () {
  var r = deepNestedArraySpread(5);
  var flat = r[0] + ',' + r[1] + '|' +
             r[2][0] + ',' + r[2][1] + '|' +
             r[2][2][0] + ',' + r[2][2][1] + ',' + r[2][2][2] + ',' + r[2][2][3] + '|' +
             r[2][3] + '|' + r[3];
  check('deep nested array spreads with calls',
        flat === '5,6|7,8|8,15,24,9|35|15');
})();

/* 4. Multiple object spreads with multi-arg calls in property values inside
   nested functions. */
function nestedObjectSpreads(x) {
  var o1 = { a: 1, b: 2 };
  var o2 = { b: 20, c: 30 };
  var o3 = { d: 40 };
  function build(k) {
    return {
      ...o1,
      p: add3(k, 1, 2),
      ...o2,
      q: add5(k, 2, 3, 4, 5),
      nested: { ...o3, r: wrapPair(k, 3), ...{ s: add3(k, k, k) } },
      ...o3,
      z: add3(10, 20, k)
    };
  }
  return build(x);
}
(function () {
  var o = nestedObjectSpreads(4);
  check('nested object spreads with calls',
        o.a === 1 && o.b === 20 && o.c === 30 && o.d === 40 &&
        o.p === 7 && o.q === 18 && o.z === 34 &&
        o.nested.d === 40 && o.nested.r === 16 && o.nested.s === 12);
})();

/* 5. Mixed array + object spreads + call spread + rest params. */
function collectRest(head, ...rest) {
  return [head, ...rest, add3(rest.length, head, 1)];
}
function mixedSpreadAndRest() {
  var a = [2, 3];
  var b = [4, 5];
  var res = collectRest(1, ...a, add3(10, 20, 30), ...b, wrapPair(3, 4));
  return { list: res, total: add5(...[1, 2], ...[3, 4], 5) };
}
(function () {
  var m = mixedSpreadAndRest();
  check('mixed spread + call spread + rest params',
        m.list.join(',') === '1,2,3,60,4,5,16,8' && m.total === 15);
})();

/* 6. Optional chaining multi-arg calls and calls inside list/arg contexts
   (exercises TOK_OPTCHAIN pn2 = pn2->pn_next fix). */
(function () {
  var calc = {
    base: 100,
    sum: function (a, b, c) { return this.base + a + b + c; }
  };
  var nil = null;
  check('optchain multi-arg call', calc.sum?.(1, 2, 3) === 106);
  check('optchain null multi-arg call', nil?.(1, 2, 3) === undefined);
  var arr = [calc.sum?.(1, 2, 3), calc.sum?.(4, 5, 6), nil?.(7, 8, 9)];
  check('optchain calls inside array literal',
        arr[0] === 106 && arr[1] === 115 && arr[2] === undefined);
  var combined = add3(calc.sum?.(1, 1, 1), calc.sum?.(2, 2, 2), (nil?.(9, 9, 9) ?? 10));
  check('optchain calls as sibling call arguments', combined === 103 + 106 + 10);
})();

/* 7. Nullish coalescing, logical assignment, and destructuring defaults
   combined with spreads inside a nested function. */
function combinedEs6(input) {
  var [first = add3(1, 2, 3), second = wrapPair(2, 3)] = input;
  var acc = null;
  acc ??= first;
  acc ||= 99;
  acc &&= add3(acc, second, 1);
  return [...[first, second], acc ?? 0];
}
check('combined destructuring defaults + logical assign + spread',
      combinedEs6([undefined, 4]).join(',') === '6,4,11');

/* 8. Getter execution during object spread (verifies SAVE_SP_AND_PC + rooting
   in JSOP_SPREADPROP during re-entrant JS call). */
(function () {
  var src = {
    get x() { return add3(10, 20, 30); },
    y: 7
  };
  var dst = { a: 1, ...src, b: add3(2, 3, 4) };
  check('object spread with getter calling nested fn',
        dst.a === 1 && dst.x === 60 && dst.y === 7 && dst.b === 9);
})();

/* 9. Stress loop: repeated deep nested spreads + inline calls to verify stack
   arena / JSInlineFrame stability over many iterations. */
(function () {
  var total = 0;
  var i;
  for (i = 0; i < 200; i++) {
    var a = manyPostSpread(i);
    var o = nestedObjectSpreads(i);
    total += a[a.length - 1] + o.nested.s;
  }
  /* a[last] = 20, o.nested.s = 3 * i; sum_{i=0..199}(20 + 3*i) = 4000 + 3*19900 = 63700 */
  check('200-iteration nested spread + inline call stress', total === 63700);
})();

if (failures) { throw new Error(failures + ' failure(s)'); }
print('ALL SPREAD STACK DEPTH TESTS PASSED');
