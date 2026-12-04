/* RetroZilla card 045: ES6 stdlib methods test (run via xpcshell) */

function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    print("PASS: " + msg);
}

/* Object */
var src = {a: 1, b: "x"};
var tgt = {c: true};
var r = Object.assign(tgt, src, {d: 4});
assert(r === tgt, "Object.assign returns target");
assert(tgt.a === 1 && tgt.b === "x" && tgt.c === true && tgt.d === 4, "Object.assign copies own props");
assert(Object.keys(src).sort().join(",") === "a,b", "Object.keys");
assert(Object.values(src).sort().join(",") === "1,x", "Object.values");
var e = Object.entries(src);
assert(e.length === 2, "Object.entries length");
var estr = e.map(function (p) { return p[0] + "=" + p[1]; }).sort().join(",");
assert(estr === "a=1,b=x", "Object.entries pairs (got " + estr + ")");
var fe = Object.fromEntries([["k", "v"], ["n", 7]]);
assert(fe.k === "v" && fe.n === 7, "Object.fromEntries");

/* Array */
assert([1, 2, 3].includes(2) === true, "includes hit");
assert([1, 2, 3].includes(9) === false, "includes miss");
assert([NaN].includes(NaN) === true, "includes NaN SameValueZero");
assert([1, 2, 3, 4].find(function (x) { return x > 2; }) === 3, "find");
assert([1, 2, 3, 4].findIndex(function (x) { return x > 2; }) === 2, "findIndex");
assert([1, 2, 3].find(function (x) { return x > 99; }) === undefined, "find miss undefined");
var of = Array.of(1, "a", null);
assert(of.length === 3 && of[1] === "a" && of[2] === null, "Array.of");
var from = Array.from("abc");
assert(from.length === 3 && from[0] === "a" && from[2] === "c", "Array.from string");
var fromMap = Array.from([1, 2, 3], function (x) { return x * 10; });
assert(fromMap.join(",") === "10,20,30", "Array.from with map fn");
var flat = [1, [2, [3, 4]], 5].flat();
assert(flat.join(",") === "1,2,3,4,5", "flat default depth 1 -> " + flat.join(","));
var flat2 = [1, [2, [3, 4]], 5].flat(2);
assert(flat2.join(",") === "1,2,3,4,5", "flat depth 2");

/* String */
assert("hello world".includes("lo wo") === true, "str includes");
assert("hello".startsWith("he") === true && "hello".startsWith("lo", 3) === true, "startsWith");
assert("hello".endsWith("lo") === true && "hello".endsWith("he", 2) === true, "endsWith");
assert("ab".repeat(3) === "ababab", "repeat");
assert("ab".repeat(0) === "", "repeat 0");
assert("5".padStart(3, "0") === "005", "padStart");
assert("5".padEnd(3, "ab") === "5ab", "padEnd");
assert("x".padStart(4) === "   x", "padStart default space");

print("All ES6 stdlib tests passed!");
