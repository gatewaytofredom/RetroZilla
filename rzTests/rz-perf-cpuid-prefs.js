// RetroZilla card 067: verify default kill-switch prefs in all.js via xpcshell
var Cc = Components.classes;
var Ci = Components.interfaces;

var prefSvc = Cc["@mozilla.org/preferences-service;1"]
                .getService(Ci.nsIPrefService);
var branch = prefSvc.getDefaultBranch("");

var expected = [
  ["gfx.mmx.enabled", true],
  ["gfx.win32.scratch_dib.enabled", true],
  ["memory.trim_on_idle", true]
];

var failures = 0;
for (var i = 0; i < expected.length; i++) {
  var name = expected[i][0];
  var want = expected[i][1];
  try {
    var got = branch.getBoolPref(name);
    if (got !== want) {
      print("FAIL: " + name + " expected " + want + " got " + got);
      failures++;
    } else {
      print("PASS: " + name + " = " + got);
    }
  } catch (e) {
    print("FAIL: " + name + " threw " + e);
    failures++;
  }
}

try {
  var tier = branch.getCharPref("gfx.cpu.tier");
  if (tier !== "auto") {
    print("FAIL: gfx.cpu.tier expected auto got " + tier);
    failures++;
  } else {
    print("PASS: gfx.cpu.tier = " + tier);
  }
} catch (e) {
  print("FAIL: gfx.cpu.tier threw " + e);
  failures++;
}

if (failures > 0) {
  throw "rz-perf-cpuid-prefs failed (" + failures + " failures)";
}
print("ALL PASS (card 067)");
