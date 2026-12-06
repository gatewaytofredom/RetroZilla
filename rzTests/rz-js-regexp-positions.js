/* Card 096: a "/" in operand position must scan as a regular expression. */
function ok(src) {
  try {
    eval(src);
  } catch (e) {
    throw new Error("FAIL: " + src + " -> " + e);
  }
}
var cases = [
  "var r = (/x/.test('x'));",
  "var r = ((/x/).test('x'));",
  "var r = ((/^\\s|\\s$/.test(' a')) ? 1 : 2);",
  "if ((/x/g.exec('x'))) {}",
  "var r = [(/x/g)];",
  "var r = [/x/, /y/];",
  "var r = String((/a[)]b/).source);",
  "var r = /x/;",
  "var r = 1 ? /x/ : /y/;",
  "var r = !/x/.test('x') && /y/.test('y') || /z/.test('z');",
  "var r = typeof /x/;",
  "var r = Math.max(/x/.source.length, 1);",
  "var r = { a: /x/ };",
  "(function () { return /x/; })();",
  "switch ('x') { case /x/.source: break; }",
  "{ /x/.test('x'); }",
  "; /x/.test('x');",
  "var f = () => /x/; if (!f().test('x')) throw 'arrow body';",
  "var g = () => 4; if (g() !== 4) throw 'empty params';",
  "var h = (() => (/x/)); if (!h().test('x')) throw 'nested';",
  "var r = (8 / 2) / 2; if (r !== 2) throw 'division';"
];
var i;
for (i = 0; i < cases.length; i++) {
  ok(cases[i]);
}
print("PASS: ALL_PASS_096");
