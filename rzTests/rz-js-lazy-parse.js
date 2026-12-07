/* RetroZilla (card 198): lazy parsing of inner function bodies.
   Runs in xpcshell AND the browser; prints one PASS line per check. */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* A comment pad that pushes an inner function body past the 128-char
   lazy threshold, including brace/quote/regex-looking decoys. */
var pad = '/* ' + new Array(201).join('x') + ' } { \' " ` ${ */';

/* ---- 1. nested closures with lazy bodies capture outer scopes ---- */
eval('function host5() { var v = 99; function g() { ' + pad +
     ' return v + 1; } return g; }');
check('lazy nested closure captures outer var', eval('host5()')() === 100);

var fns = [];
eval('function host5b() { for (let i = 0; i < 4; i++) ' +
     'fns.push(function () { ' + pad + ' return i; }); }');
eval('host5b()');
check('lazy closures in for-let loop capture per-iteration values',
      fns.map(function (f) { return f(); }).join(',') === '0,1,2,3');

/* ---- 2. toString() of a never-called lazy function ---- */
eval('function host10() { function ts() { ' + pad + ' return 1; } return ts; }');
var tf = eval('host10()');
var tstr = tf.toString();
check('toString of uncalled lazy fn is a function source',
      tstr.length > 0 && tstr.indexOf('function') >= 0);
check('calling lazy fn after toString works', tf() === 1);

/* ---- 3. template literals, regexes, comments in skipped bodies ---- */
eval('function hostT() { function t(a) { ' + pad +
     ' var re = /a{2,3}b\\/c/g; var s = `x${ 1 + 2 }y${ `n${3}` }z`; ' +
     ' /* } { */ var q = "a}b{c"; return a + re.source + s + q; } return t; }');
var tr = eval('hostT()')(1);
check('regex/template/string decoys in skipped body parse right',
      tr === '1a{2,3}b\\/cx3yn3zz a}b{c'.replace(' ', '') ||
      tr.indexOf('a{2,3}b') > 0 && tr.indexOf('x3y') > 0 &&
      tr.indexOf('n3z') > 0 && tr.indexOf('a}b{c') > 0);

/* ---- 4. syntax error reporting: lazy body error surfaces at first call ---- */
var loadOk = true;
try {
  eval('function hostBad() { function bad() { ' + pad + ' var x = ; } return 1; }');
} catch (e) { loadOk = false; }
check('lazy body with syntax error does not break host compile', loadOk);
var badFn = null;
eval('function hostBad2() { function bad2() { ' + pad + ' var y = ; } badFn = bad2; }');
eval('hostBad2()');
var threwSyntax = false;
try { badFn(); } catch (e) { threwSyntax = (e instanceof SyntaxError); }
check('first call of broken lazy fn throws SyntaxError', threwSyntax);

/* ---- 5. fallbacks: IIFE, eval, with, yield/await, small bodies ---- */
check('big IIFE parsed eagerly and works',
      eval('(function () { ' + pad + ' return 7; })()') === 7);
var wob = { q: 5 };
eval('function hostW() { function w() { ' + pad +
     ' with (wob) { return q + 1; } } return w; }');
check('with inside body falls back and works', eval('hostW()')() === 6);
eval('function hostE() { function e() { ' + pad + " return eval('2+3'); } return e; }");
check('eval inside body falls back and works', eval('hostE()')() === 5);
eval('function hostS() { function s() { return 3; } return s; }');
check('small body (<128 chars) still works', eval('hostS()')() === 3);
eval('function hostG() { function* gen() { ' + pad + ' yield 1; yield 2; } return gen; }');
var git = eval('hostG()')(), gacc = [];
for (var gv of git) gacc.push(gv);
check('generator body falls back and works', gacc.join(',') === '1,2');

/* ---- 6. arguments / this / arrow / lazy-in-lazy ---- */
eval('function hostA() { function ag() { ' + pad +
     ' return arguments.length + arguments[0]; } return ag; }');
check('arguments object in lazy fn', eval('hostA()')(5) === 6);
eval('var lazyObj = { q: 42, m: function () { ' + pad + ' return this.q; } };');
check('this in lazy method', lazyObj.m() === 42);
eval('function hostAr() { var w = 10; var a = () => { ' + pad +
     ' return w * 2; }; return a; }');
check('arrow function with lazy body', eval('hostAr()')() === 20);
eval('function hostLL() { function mid() { ' + pad + ' function deep() { ' + pad +
     " return 'deep-ok'; } return deep; } return mid; }");
check('lazy inside lazy body', eval('hostLL()')()() === 'deep-ok');

/* ---- 7. large synthetic bundle: correctness + parse timing ---- */
var parts = ['function bigBundle() { var acc = 0;'];
var bpad = '/* ' + new Array(120).join('y') + " */ var unused = {a:1,b:'x{}',c:/re{g/};";
for (var i = 0; i < 3000; i++)
  parts.push('function inner' + i + '(a) { ' + bpad + bpad + ' return a * ' + i + '; }');
for (var i = 0; i < 3000; i += 20)
  parts.push('acc += inner' + i + '(' + i + ');');
parts.push('return acc; }');
var bundleSrc = parts.join('\n');
var t0 = Date.now();
eval(bundleSrc);
var t1 = Date.now();
var bundleResult = bigBundle();
var t2 = Date.now();
check('2MB-ish synthetic bundle with lazy inner fns computes correctly',
      bundleResult === 445510000);
check('bundle parse+run under 30s sanity bound', (t1 - t0) < 30000);
print('INFO: bundle bytes=' + bundleSrc.length + ' parse+exec ms=' +
      (t1 - t0) + ' call ms=' + (t2 - t1));

if (failures === 0) print('PASS: all lazy-parse checks passed');
else print('FAIL: ' + failures + ' lazy-parse checks failed');
