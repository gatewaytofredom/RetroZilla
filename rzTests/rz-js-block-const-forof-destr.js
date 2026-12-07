/* RetroZilla (card 162): ES6 for-of destructuring declarations and
 * block-scoped const in sibling/nested blocks.
 * Runs in xpcshell AND in the browser (print shim); prints PASS lines. */

function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    print("PASS: " + msg);
}

/* --- for-of with destructuring declarations --- */

(function () {
    var s = "";
    for (let [k, v] of Object.entries({a: 1, b: 2})) {
        s += k + "=" + v + ";";
    }
    assert(s === "a=1;b=2;" || s === "b=2;a=1;",
           "for (let [k, v] of Object.entries(obj)) destructures pairs");
})();

(function () {
    var s = "";
    for (const {a, b = 2} of [{a: 1}, {a: 3, b: 4}]) {
        s += a + "," + b + ";";
    }
    assert(s === "1,2;3,4;", "for (const {a, b = 2} of arr) object pattern + default");
})();

(function () {
    var s = "";
    for (var [k, v] of [["x", 5], ["y", 6]]) {
        s += k + "=" + v + ";";
    }
    assert(s === "x=5;y=6;", "for (var [k, v] of arr) var array pattern");
})();

(function () {
    var s = "";
    for (let [a, [b, c]] of [[1, [2, 3]]]) {
        s += a + b + c;
    }
    assert(s === "6", "for-of nested array pattern");
})();

(function () {
    var s = "";
    for (let {x, y = 5} of [{x: 1}, {x: 2, y: 9}]) {
        s += x + "/" + y + ";";
    }
    assert(s === "1/5;2/9;", "for-of object pattern with default value");
})();

(function () {
    var s = "";
    for (let ch of "ab") {
        s += ch;
    }
    assert(s === "ab", "for (let ch of string) iterates chars");
})();

(function () {
    function collect(o) {
        var s = "";
        for (let [k, v] of Object.entries(o)) {
            s += k + v;
        }
        return s;
    }
    assert(collect({m: 7}) === "m7", "for-of destructuring inside a function");
})();

(function () {
    var s = "";
    for (var [k, v] in {p: 9}) {
        s += k + "=" + v;
    }
    assert(s === "p=9", "for (var [k, v] in obj) for-in destructuring still works");
})();

/* --- block-scoped const across sibling / nested blocks --- */

(function () {
    { const a = 1; }
    { const a = 2; }
    assert(true, "sibling blocks { const a = 1; } { const a = 2; } allowed");
})();

(function () {
    const a = 1;
    var inner = 0;
    {
        const a = 2;
        inner = a;
    }
    assert(inner === 2 && a === 1,
           "nested shadowing: inner block const shadows, outer keeps value");
})();

(function () {
    var s = "";
    {
        const a = 1;
        s += a;
        {
            const a = 2;
            s += a;
        }
        s += a;
    }
    assert(s === "121", "nested block const values read correctly");
})();

(function () {
    function f() {
        { const w = 1; }
        { const w = 2; }
        return "ok";
    }
    assert(f() === "ok", "sibling block const inside a function");
})();

(function () {
    var s = "";
    for (let i = 0; i < 2; i++) {
        const q = i * 10;
        s += q;
    }
    assert(s === "010", "const declared in for-loop body block");
})();

(function () {
    const c = 5;
    assert(c === 5, "top-level function const still works");
})();

/* --- duplicate declarations stay safe (clean error, no crash) --- */

(function () {
    var err = null;
    try {
        eval("{ const d162 = 1; const d162 = 2; }");
    } catch (ex) {
        err = ex;
    }
    assert(err !== null, "same-block duplicate const raises a clean error");
})();

(function () {
    var err = null;
    try {
        eval("{ let e162 = 1; let e162 = 2; }");
    } catch (ex) {
        err = ex;
    }
    assert(err !== null, "same-block duplicate let raises a clean error");
})();

(function () {
    var err = null;
    try {
        eval("const g162 = 1; const g162 = 2;");
    } catch (ex) {
        err = ex;
    }
    assert(err !== null, "top-level duplicate const raises a clean error");
})();

print("PASS: rz-js-block-const-forof-destr completed");
