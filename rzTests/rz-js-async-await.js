function assert(cond, msg) {
  if (!cond) {
    throw new Error("FAIL: " + msg);
  }
}

// 1. Contextual `async` outside async declarations
var async = 123;
assert(async === 123, "var async = 123 works");

// 2. async function declaration + await
async function fetchVal(x) {
  let a = await Promise.resolve(x);
  let b = await (a + 10);
  return a + b;
}

// 3. async arrow functions (0, 1, N params)
const asyncArrow1 = async x => await Promise.resolve(x * 2);
const asyncArrowN = async (a, b) => {
  const sum = await Promise.resolve(a + b);
  return sum + 1;
};

// 4. try/catch around rejected await
async function testReject() {
  try {
    await Promise.reject(new Error("async_boom"));
    return "unreachable";
  } catch (e) {
    return "caught:" + e.message;
  }
}

// 5. async lexical `this` in arrow
const obj = {
  base: 50,
  run: async function() {
    const inner = async () => await Promise.resolve(this.base + 5);
    return await inner();
  }
};

Promise.all([
  fetchVal(5),
  asyncArrow1(7),
  asyncArrowN(3, 4),
  testReject(),
  obj.run()
]).then(vals => {
  try {
    assert(vals[0] === 20, "fetchVal(5) == 20 (got " + vals[0] + ")");
    assert(vals[1] === 14, "asyncArrow1(7) == 14 (got " + vals[1] + ")");
    assert(vals[2] === 8, "asyncArrowN(3,4) == 8 (got " + vals[2] + ")");
    assert(vals[3] === "caught:async_boom", "try/catch await reject (got " + vals[3] + ")");
    assert(vals[4] === 55, "async lexical this == 55 (got " + vals[4] + ")");
    print("ALL_PASS_090_ASYNC");
    print("PASS: ALL_PASS_090_ASYNC");
  } catch (e) {
    print("ERR: " + e.message);
    throw e;
  }
});
