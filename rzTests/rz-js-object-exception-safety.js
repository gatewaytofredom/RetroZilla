/* RetroZilla (card 163): Object.assign / Object.keys / Object.values /
   Object.entries must not crash the engine when getters, setters,
   enumeration or coercion throw. Run in xpcshell; any uncaught exception
   or signal makes the process exit non-zero. */

var passed = 0;
function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    passed++;
    print("PASS: " + msg);
}

function assertThrows(expectedCtor, fn, msg) {
    var threw = false;
    try {
        fn();
    } catch (e) {
        threw = true;
        assert(e instanceof expectedCtor,
               msg + " (threw " + e + ")");
        return;
    }
    assert(threw, msg + " (no exception thrown)");
}

/* --- coercion of null/undefined must throw TypeError, not crash --- */

assertThrows(TypeError, function() { Object.keys(undefined); },
             "Object.keys(undefined) throws TypeError");
assertThrows(TypeError, function() { Object.keys(null); },
             "Object.keys(null) throws TypeError");
assertThrows(TypeError, function() { Object.values(undefined); },
             "Object.values(undefined) throws TypeError");
assertThrows(TypeError, function() { Object.values(null); },
             "Object.values(null) throws TypeError");
assertThrows(TypeError, function() { Object.entries(undefined); },
             "Object.entries(undefined) throws TypeError");
assertThrows(TypeError, function() { Object.entries(null); },
             "Object.entries(null) throws TypeError");
assertThrows(TypeError, function() { Object.assign(undefined, {}); },
             "Object.assign(undefined, {}) throws TypeError");
assertThrows(TypeError, function() { Object.assign(null, {}); },
             "Object.assign(null, {}) throws TypeError");
assertThrows(TypeError, function() { Object.keys(); },
             "Object.keys() with no args throws TypeError");

/* --- throwing getter during enumeration must propagate, not crash --- */

/* Only one enumerable throwing getter: this engine enumerates properties in
   reverse insertion order, so keep the test independent of that order. */
var trapped = {
    get a() { throw new RangeError("getter a"); }
};
Object.defineProperty(trapped, "b", {
    get: function() { throw new Error("getter b"); },
    enumerable: false
});

assertThrows(RangeError, function() { Object.values(trapped); },
             "Object.values propagates throwing getter");
assertThrows(RangeError, function() { Object.entries(trapped); },
             "Object.entries propagates throwing getter");
assertThrows(RangeError, function() { Object.keys(trapped); },
             "Object.keys propagates throwing getter");

/* --- throwing setter on the assign target must propagate, not crash --- */

var target = {};
Object.defineProperty(target, "attr", {
    set: function(_) { throw new RangeError("setter attr"); }
});
assertThrows(RangeError, function() { Object.assign(target, { attr: 1 }); },
             "Object.assign propagates throwing setter");

/* --- throwing getter on the assign source must propagate, not crash --- */

var evilSource = {
    get x() { throw new RangeError("source getter"); }
};
assertThrows(RangeError, function() { Object.assign({}, evilSource); },
             "Object.assign propagates source getter throw");

/* --- GC pressure inside getters: rooting of iterator/array must hold --- */

var gcTrap = {
    get a() {
        var junk = [];
        for (var i = 0; i < 2000; i++) {
            junk.push({ idx: i, s: "padding" + i });
        }
        throw new RangeError("gc getter");
    }
};
assertThrows(RangeError, function() { Object.values(gcTrap); },
             "Object.values survives GC in getter");
assertThrows(RangeError, function() { Object.entries(gcTrap); },
             "Object.entries survives GC in getter");
assertThrows(RangeError, function() { Object.assign({}, gcTrap); },
             "Object.assign survives GC in getter");

/* --- normal behavior still intact --- */

var src = { a: 1, b: 2 };
var keys = Object.keys(src);
assert(keys.length === 2 && keys.indexOf("a") !== -1 && keys.indexOf("b") !== -1,
       "Object.keys returns own enumerable keys");
var vals = Object.values(src);
assert(vals.length === 2 && vals.indexOf(1) !== -1 && vals.indexOf(2) !== -1,
       "Object.values returns values");
var ent = Object.entries(src);
assert(ent.length === 2 && ent[0].length === 2,
       "Object.entries returns [key, value] pairs");
var dest = Object.assign({}, src);
assert(dest.a === 1 && dest.b === 2 && dest !== src,
       "Object.assign copies properties and returns target");
assert(Object.assign({ a: 9 }, { a: 1 }).a === 1,
       "Object.assign later sources override");
var skipped = Object.assign({}, 0, null, undefined);
assert(skipped !== null && typeof skipped === "object",
       "Object.assign skips null/undefined sources without throwing");
var primDest = Object.assign("ab", { c: 3 });
assert(primDest.c === 3, "Object.assign accepts primitive target (boxed)");

/* --- repeated error paths keep the temp root stack balanced --- */

for (var k = 0; k < 50; k++) {
    try { Object.keys(undefined); } catch (e) { }
    try { Object.values(trapped); } catch (e) { }
    try { Object.assign(target, { attr: 1 }); } catch (e) { }
}
assert(Object.keys({ z: 1 }).length === 1,
       "engine still healthy after repeated exception paths");

print("ALL " + passed + " CHECKS PASSED");
