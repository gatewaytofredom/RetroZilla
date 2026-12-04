/* RetroZilla card 065: GC/arena profile smoke test (run via xpcshell).
   Allocation-heavy loop must complete with bounded, crash-free GC. */

function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    print("PASS: " + msg);
}

var keep = [];
for (var i = 0; i < 2000; i++) {
    var a = [];
    for (var j = 0; j < 100; j++)
        a.push({x: j, s: "item" + j});
    if (i % 100 === 0)
        keep.push(a);
}
assert(keep.length === 20, "allocation loop completed");
if (typeof gc === "function")
    gc();
assert(keep[0].length === 100 && keep[19][99].x === 99, "retained data intact after gc");
/* churn to force multiple GC cycles */
for (var k = 0; k < 5000; k++) {
    var tmp = new Array(50);
    for (var m = 0; m < 50; m++)
        tmp[m] = k * m;
}
if (typeof gc === "function")
    gc();
assert(true, "churn loop with GC cycles completed without crash");
print("All GC/arena profile tests passed!");
