/* RetroZilla (card 040): ES6 rest parameters and spread syntax */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* array spread */
var sp1 = [1,2];
var sp2 = [0,...sp1,3];
check('array spread basic', sp2.join(",")==="0,1,2,3");
check('array spread multi', [1,...[2,3],4].join("-")==="1-2-3-4");
check('array spread only', [...[1,2]].join("-")==="1-2");
check('array spread string', [..."ab"].join("")==="ab");
check('array spread empty', [...[]].length===0);
check('array no spread intact', [1,2].join("-")==="1-2");

/* call spread */
function csLen(){ return arguments.length; }
check('call spread args', csLen(...[1,2,3])===3);
function csSum(a,b,c){ return a+b+c; }
check('call spread sum', csSum(...[1,2,3])===6);
check('call spread mixed', csSum(1,...[2,3])===6);
var csObj = { m:function(){ return this.x+arguments.length; }, x:10 };
check('call spread method this', csObj.m(...[1,2])===12);
check('call spread empty', csLen(...[])===0);

/* rest parameters */
function r1(...rest){ return rest.length; }
check('rest basic', r1(1,2)===2);
function r2(...rest){ return Object.prototype.toString.call(rest)==="[object Array]"; }
check('rest is array', r2(1,2)===true);
function r3(...r){ return r[0]+r[1]; }
check('rest values', r3(7,8)===15);
function r4(a,b,...rest){ return a+":"+rest.join(","); }
check('rest after params', r4(1,2,3,4)==="1:3,4");
function r5(a,...rest){ return rest.length; }
check('rest empty', r5(1)===0);
function r6(x,...r){ return x+r.length; }
check('rest with spread call', r6(...[5,6,7])===7);

/* object spread */
var osrc = {a:1,b:2};
var osp = {...osrc, c:3};
check('object spread', osp.a===1 && osp.b===2 && osp.c===3);
var oso = {...{a:1}, a:9};
check('object spread override', oso.a===9);
check('object spread empty', {...{},a:1}.a===1);

if (failures) { throw failures + ' FAILURES'; }
print('ALL REST/SPREAD TESTS PASSED');
