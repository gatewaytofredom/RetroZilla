// RetroZilla Card 076 xpcshell verification: tri-state hardware capability prefs
var prefSvc = Components.classes["@mozilla.org/preferences-service;1"]
  .getService(Components.interfaces.nsIPrefService);
var branch = prefSvc.getBranch("");

var expected = [
  "memory.low_ram_mode",
  "gfx.rdp.optimize",
  "gfx.ddraw.yuv_overlay",
  "gfx.opengl.accel",
  "media.dsound.hardware_dsp",
  "image.jpeg.fast_dct"
];

for (var i = 0; i < expected.length; i++) {
  var name = expected[i];
  var val = branch.getCharPref(name);
  if (val !== "auto") {
    throw new Error("Expected " + name + " == 'auto', got '" + val + "'");
  }
}

print("PASS: all 6 nsHardwareCaps tri-state prefs default to 'auto'");
