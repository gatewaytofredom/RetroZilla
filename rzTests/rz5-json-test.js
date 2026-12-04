/* JSON.parse / JSON.stringify test for RetroZilla SpiderMonkey */

function assert(cond, msg) {
    if (!cond) {
        print("FAIL: " + msg);
        throw new Error("Assertion failed: " + msg);
    }
    print("PASS: " + msg);
}

/* --- JSON.parse tests --- */

var obj = JSON.parse('{"a":1,"b":"hello","c":true,"d":null,"e":[1,2,3]}');
assert(obj.a === 1, "parse object number property");
assert(obj.b === "hello", "parse object string property");
assert(obj.c === true, "parse object boolean property");
assert(obj.d === null, "parse object null property");
assert(obj.e.length === 3, "parse nested array length");
assert(obj.e[2] === 3, "parse nested array element");

var arr = JSON.parse('[1, 2.5, "x", false, null]');
assert(arr.length === 5, "parse array length");
assert(arr[0] === 1, "parse array int");
assert(arr[1] === 2.5, "parse array float");
assert(arr[2] === "x", "parse array string");
assert(arr[3] === false, "parse array boolean");
assert(arr[4] === null, "parse array null");

var s = JSON.parse('"Hello\\nWorld\\u0041"');
assert(s === "Hello\nWorldA", "parse string escapes and unicode");

assert(JSON.parse('true') === true, "parse true literal");
assert(JSON.parse('false') === false, "parse false literal");
assert(JSON.parse('null') === null, "parse null literal");
assert(JSON.parse('42') === 42, "parse integer");
assert(JSON.parse('-3.14') === -3.14, "parse negative float");
assert(JSON.parse('"simple"') === "simple", "parse simple string");

/* Invalid JSON should throw */
var threw = false;
try { JSON.parse('{invalid}'); } catch (e) { threw = (e instanceof SyntaxError || e.name === "SyntaxError"); }
assert(threw, "parse invalid JSON throws SyntaxError");

threw = false;
try { JSON.parse(''); } catch (e) { threw = true; }
assert(threw, "parse empty string throws");

/* --- JSON.stringify tests --- */

assert(JSON.stringify({a:1, b:"x"}) === '{"a":1,"b":"x"}', "stringify simple object");
assert(JSON.stringify([1,2,3]) === '[1,2,3]', "stringify array");
assert(JSON.stringify("hello") === '"hello"', "stringify string");
assert(JSON.stringify(42) === '42', "stringify number");
assert(JSON.stringify(true) === 'true', "stringify boolean");
assert(JSON.stringify(null) === 'null', "stringify null");
assert(JSON.stringify(-3.5) === '-3.5', "stringify negative float");

var nested = JSON.stringify({a:{b:[1,2,{c:"x"}]}});
var parsed = JSON.parse(nested);
assert(parsed.a.b[2].c === "x", "stringify/parse round-trip nested");

/* Circular reference should throw */
threw = false;
var circ = {}; circ.self = circ;
try { JSON.stringify(circ); } catch (e) { threw = true; }
assert(threw, "stringify circular reference throws");

/* toJSON support */
var withToJSON = { toJSON: function() { return {custom: true}; } };
assert(JSON.stringify(withToJSON) === '{"custom":true}', "stringify calls toJSON");

print("All JSON tests passed!");
