function assert(cond, msg) {
  if (!cond) {
    throw new Error("FAIL: " + msg);
  }
}

// 1. Default `let`
let x = 10;
assert(x === 10, "let in default mode");
{
  let x = 20;
  assert(x === 20, "let block scoping");
}
assert(x === 10, "outer let preserved");

let sum = 0;
for (let i = 0; i < 4; i++) {
  sum += i;
}
assert(sum === 6, "for (let i = 0; ...)");

let obj = { let: 42 };
assert(obj.let === 42, "obj.let property access");

// 2. Arrow functions
const add = (a, b) => a + b;
assert(add(3, 4) === 7, "2-param expr arrow");

const sq = x => x * x;
assert(sq(5) === 25, "1-param expr arrow");

const zero = () => 99;
assert(zero() === 99, "0-param expr arrow");

const block = (a, b = 10, ...rest) => {
  return a + b + rest.length;
};
assert(block(1) === 11, "default param in arrow");
assert(block(1, 2, 3, 4) === 5, "rest param in arrow");

// Lexical `this`
const holder = {
  val: 123,
  getFn: function() {
    return () => () => this.val;
  }
};
const inner = holder.getFn()();
assert(inner.call({ val: 999 }) === 123, "nested arrow preserves lexical this");

// Calling arrow with `new` throws TypeError
let threw = false;
try {
  new add(1, 2);
} catch (e) {
  threw = (e instanceof TypeError);
}
assert(threw, "new arrow throws TypeError");

// 3. Template literals
const name = "RetroZilla";
assert(`Hello, ${name}!` === "Hello, RetroZilla!", "basic template literal");
assert(`line1\nline2` === "line1\nline2", "escape in template");
const ml = `a
b`;
assert(ml === "a\nb", "multiline template");
assert(`nested ${`v${1 + 1}`} ${ { k: 5 }.k }` === "nested v2 5", "nested template & object literal");

// Tagged template with .raw
function tag(strings, v1, v2) {
  return strings[0] + "|" + strings.raw[0] + "|" + v1 + "|" + v2;
}
const tagged = tag`a\nb${10}c${20}`;
assert(tagged === "a\nb|a\\nb|10|20", "tagged template with .raw");

print("PASS: ALL_PASS_088");
