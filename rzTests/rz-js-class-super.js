/* RetroZilla (card 041): ES6 class, extends, super, static methods */
var failures = 0;
function check(name, cond) {
  if (cond) { print('PASS: ' + name); }
  else { failures++; print('FAIL: ' + name); }
}

/* basic class */
class Point {
  constructor(x, y) { this.x = x; this.y = y; }
  sum() { return this.x + this.y; }
}
var p = new Point(3, 4);
check('class instance', p instanceof Point);
check('constructor sets props', p.x === 3 && p.y === 4);
check('method works', p.sum() === 7);
check('method on prototype', typeof Point.prototype.sum === 'function');

/* extends + super() */
class Animal {
  constructor(name) { this.name = name; }
  speak() { return this.name + ' makes a sound'; }
}
class Dog extends Animal {
  constructor(name, breed) { super(name); this.breed = breed; }
  speak() { return this.name + ' barks'; }
  static create() { return new Dog('rex', 'mutt'); }
}
var d = new Dog('fido', 'collie');
check('extends instanceof parent', d instanceof Animal);
check('extends instanceof child', d instanceof Dog);
check('super ctor sets parent prop', d.name === 'fido');
check('child prop', d.breed === 'collie');
check('overridden method', d.speak() === 'fido barks');
var a2 = new Animal('cat');
check('parent method intact', a2.speak() === 'cat makes a sound');
check('static method', Dog.create().speak() === 'rex barks');
check('static not on prototype', typeof Dog.prototype.create === 'undefined');

/* super method call */
class Base {
  constructor() { this.v = 10; }
  get() { return this.v; }
}
class Sub extends Base {
  constructor() { super(); this.v = 20; }
  get() { return super.get() + 1; }
  getDirect() { return super.get; }
}
var s = new Sub();
check('super method call', s.get() === 21);
check('super method value', typeof s.getDirect() === 'function');

/* default constructor with extends forwards arguments */
class P2 { constructor(a, b) { this.t = a + b; } }
class C2 extends P2 {}
var c2 = new C2(2, 5);
check('default ctor forwards args', c2.t === 7);

/* class expression */
var Square = class {
  constructor(side) { this.side = side; }
  area() { return this.side * this.side; }
};
check('class expression', new Square(4).area() === 16);

/* anonymous class expression */
var anon = new (class extends Animal {
  constructor() { super('anon'); }
})();
check('anonymous class expression', anon instanceof Animal && anon.name === 'anon');

/* class inside function (local binding) */
function makeClass() {
  class Inner { constructor() { this.ok = true; } }
  return new Inner();
}
check('class in function scope', makeClass().ok === true);

/* method with default + rest params (cards 039/040 interop) */
class WithParams {
  constructor(a, ...rest) { this.a = a; this.rest = rest; }
  m(x = 9, ...r) { return x + r.length; }
}
var wp = new WithParams(1, 2, 3);
check('rest param in ctor', wp.rest.length === 2 && wp.rest[0] === 2);
check('default+rest in method', wp.m() === 9 && wp.m(1, 5, 6) === 3);

/* spread in super call */
class A3 { constructor(x, y) { this.s = x + y; } }
class B3 extends A3 { constructor(...args) { super(...args); } }
check('spread in super call', new B3(3, 4).s === 7);

if (failures) { throw failures + ' FAILURES'; }
print('ALL CLASS TESTS DONE');
