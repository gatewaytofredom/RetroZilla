/* RetroZilla (card 039): ES6 destructuring and default parameters */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* array destructuring */
check('array basic', (function(){ var [a,b]=[1,2]; return a===1 && b===2; })());
check('array hole', (function(){ var [,c]=[1,2]; return c===2; })());
check('array missing -> undefined', (function(){ var [a,b]=[1]; return b===undefined; })());
check('array assignment', (function(){ var a,b; [a,b]=[3,4]; return a===3 && b===4; })());
check('array default missing', (function(){ var [a=5]=[]; return a===5; })());
check('array default present', (function(){ var [a=5]=[9]; return a===9; })());
check('array default falsy kept', (function(){ var [a=5]=[0]; return a===0; })());
check('array second default', (function(){ var [a,b=2]=[1,8]; return a===1 && b===8; })());
check('array second default missing', (function(){ var [a,b=2]=[1]; return a===1 && b===2; })());
check('array nested', (function(){ var [a,[b]]=[1,[2]]; return a===1 && b===2; })());

/* object destructuring */
check('object basic', (function(){ var {x:x,y:y}={x:1,y:2}; return x===1 && y===2; })());
check('object shorthand', (function(){ var o={x:1,y:2}; var {x,y}=o; return x===1 && y===2; })());
check('object rename', (function(){ var {a:b}={a:9}; return b===9; })());
check('object default shorthand', (function(){ var {a=3}={}; return a===3; })());
check('object default present', (function(){ var {a=3}={a:7}; return a===7; })());
check('object default renamed', (function(){ var {a:b=2}={}; return b===2; })());
check('object default renamed present', (function(){ var {a:b=2}={a:9}; return b===9; })());
check('object assignment', (function(){ var a; ({a}={a:4}); return a===4; })());
check('object nested', (function(){ var {a:{b}}={a:{b:6}}; return b===6; })());

/* default parameters */
check('default param used', (function(){ function f(x=1){return x;} return f()===1; })());
check('default param overridden', (function(){ function f(x=1){return x;} return f(9)===9; })());
check('default param null kept', (function(){ function f(x=1){return x;} return f(null)===null; })());
check('multiple defaults', (function(){ function f(x,y=10){return x+","+y;} return f(1)==="1,10" && f(1,2)==="1,2"; })());
function l2r(x=1,y=20){return x+","+y;}
check('defaults left-to-right', l2r()==="1,20" && l2r(5)==="5,20" && l2r(5,6)==="5,6");
check('default expr side effect once', (function(){ var n=0; function f(x=n++){return x;} f(); f(7); return n===1; })());

/* destructuring formal parameters */
check('array param', (function(){ function f([x,y]){return x+","+y;} return f([1,2])==="1,2"; })());
check('array param default', (function(){ function f([x,y]=[7,8]){return x+","+y;} return f()==="7,8" && f([1,2])==="1,2"; })());
check('object param default', (function(){ function f({a,b=5}={}){return a+","+b;} return f({a:1})==="1,5" && f({a:2,b:8})==="2,8" && f()==="undefined,5"; })());

if (failures) { throw failures + ' FAILURES'; }
print('ALL DESTRUCTURING/DEFAULT TESTS PASSED');
