/* ES2015+ RegExp flags (u, s, y, d) test for RetroZilla SpiderMonkey */

function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    print("PASS: " + msg);
}

/* --- 1. literals and new RegExp() accept u, s, y, d without SyntaxError --- */

var litU = /a/u;
var litS = /a.b/s;
var litY = /abc/y;
var litD = /a/d;
var litAll = /x/dgimsuy;
assert(true, "regexp literals with u/s/y/d flags parse without SyntaxError");

var ctorU = new RegExp("a", "u");
var ctorS = new RegExp("a.b", "s");
var ctorY = new RegExp("abc", "y");
var ctorD = new RegExp("a", "d");
var ctorAll = new RegExp("x", "yudgims");
assert(true, "new RegExp(pat, flags) accepts u/s/y/d without SyntaxError");

/* invalid flags must still throw SyntaxError */
var threw = false;
try {
    new RegExp("a", "z");
} catch (e) {
    threw = (e instanceof SyntaxError);
}
assert(threw, "new RegExp with invalid flag still throws SyntaxError");

/* --- 2. dotAll (s) --- */

assert(/a.b/s.test("a\nb") === true, "/a.b/s matches 'a\\nb'");
assert(/a.b/.test("a\nb") === false, "/a.b/ (no s) does not match 'a\\nb'");
assert(/a.b/s.test("axb") === true, "/a.b/s still matches ordinary chars");
assert(new RegExp("a.b", "s").test("a\rb") === true, "dotAll matches CR too");

/* --- 3. sticky (y) --- */

var st = /abc/y;
st.lastIndex = 0;
assert(st.test("abc") === true, "sticky matches at lastIndex 0");
assert(st.lastIndex === 3, "sticky updates lastIndex after match");

st.lastIndex = 0;
assert(st.test("xabc") === false, "sticky fails when match is not at lastIndex");
assert(st.lastIndex === 0, "sticky resets lastIndex to 0 on failure");

st.lastIndex = 1;
assert(st.test("xabc") === true, "sticky matches when pattern is at lastIndex");
assert(st.lastIndex === 4, "sticky lastIndex advances to end of match");

var st2 = /b/y;
assert(st2.exec("abc") === null, "sticky exec fails off-position");
st2.lastIndex = 1;
var m = st2.exec("abc");
assert(m !== null && m[0] === "b" && m.index === 1, "sticky exec matches at lastIndex");

var stg = /a/gy;
var m1 = stg.exec("aa");
assert(m1 !== null && m1.index === 0 && stg.lastIndex === 1, "gy first exec at 0");
var m2 = stg.exec("aa");
assert(m2 !== null && m2.index === 1 && stg.lastIndex === 2, "gy second exec at 1");
assert(stg.exec("aa") === null && stg.lastIndex === 0, "gy exhausts and resets");

/* --- 4. unicode (u): \u{XXXX} escapes --- */

assert(/\u{41}/u.test("A") === true, "/\\u{41}/u matches 'A'");
assert(/\u{41}/u.test("B") === false, "/\\u{41}/u rejects 'B'");
assert(/\u{1F600}/u.test("\uD83D\uDE00") === true,
       "/\\u{1F600}/u matches astral char as surrogate pair");
assert(/\u{1F600}/u.test("x") === false, "/\\u{1F600}/u rejects 'x'");
assert(new RegExp("\\u{62}", "u").test("b") === true,
       "new RegExp with \\u{62} and u flag matches 'b'");
assert(/abc/u.test("abc") === true, "plain pattern works with u flag");
assert(/[\u{61}-\u{63}]/u.test("b") === true, "\\u{...} inside class (BMP)");

/* --- 5. boolean flag properties and sorted .flags --- */

var r1 = /a/gim;
assert(r1.global === true && r1.ignoreCase === true && r1.multiline === true,
       "legacy flag properties still correct");
assert(r1.unicode === false && r1.dotAll === false &&
       r1.sticky === false && r1.hasIndices === false,
       "new flag properties default to false");
assert(r1.flags === "gim", ".flags sorted (gim)");

var r2 = /a/usy;
assert(r2.unicode === true && r2.dotAll === true && r2.sticky === true,
       "u/s/y properties true on /a/usy");
assert(r2.hasIndices === false && r2.global === false, "unset props false");
assert(r2.flags === "suy", ".flags sorted alphabetically (suy)");

var r3 = new RegExp("a", "d");
assert(r3.hasIndices === true && r3.flags === "d", "hasIndices true, flags 'd'");

var r4 = /a/dgimsuy;
assert(r4.hasIndices === true && r4.global === true && r4.ignoreCase === true &&
       r4.multiline === true && r4.dotAll === true && r4.unicode === true &&
       r4.sticky === true, "all seven flags set");
assert(r4.flags === "dgimsuy", ".flags fully sorted (dgimsuy)");

var r5 = new RegExp("x", "yud");
assert(r5.flags === "duy", "constructor flags re-sorted (duy)");

/* --- 6. toString includes flags in sorted order --- */

assert(String(/a/su) === "/a/su", "toString of /a/su");
assert(String(new RegExp("a", "yg")) === "/a/gy", "toString sorts constructor flags");
assert(String(/a/dgimsuy) === "/a/dgimsuy", "toString with all flags");

/* --- 7. non-sticky/global behavior unchanged --- */

var plain = /b/;
assert(plain.test("abc") === true, "plain search still finds 'b' anywhere");
assert(plain.lastIndex === 0, "non-global/non-sticky leaves lastIndex 0");

print("ALL TESTS PASSED");
