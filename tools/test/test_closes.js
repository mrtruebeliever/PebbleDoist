// Checks src/pkjs/closes.js (completing several tasks at once).
// Run: node tools/test/test_closes.js
var assert = require('assert');
var closes = require('../../src/pkjs/closes');

function rig() {
  var r = { asked: [], cbs: {}, settled: [] };
  r.c = closes.create(function (id, cb) { r.asked.push(id); r.cbs[id] = cb; },
                      function (ok) { r.settled.push(ok); });
  return r;
}
function ids(l) { return l.map(function (t) { return t.id; }).join(' '); }

// A batch: four side by side, the rest after them, and one reload at the end.
var r = rig();
assert.strictEqual(r.c.add('a\nb\nc\nd\ne', 1), true);
assert.strictEqual(r.asked.join(' '), 'a b c d');
r.cbs.b(true);
assert.strictEqual(r.asked.join(' '), 'a b c d e');
['a', 'c', 'd'].forEach(function (id) { r.cbs[id](true); });
assert.deepStrictEqual(r.settled, []);
// A list loaded meanwhile leaves out what is still under way.
assert.strictEqual(ids(r.c.without([{ id: 'a' }, { id: 'e' }, { id: 'f' }])), 'a f');
assert.strictEqual(r.c.without(null), null);
r.cbs.e(true);
assert.deepStrictEqual(r.settled, [true]);
assert.strictEqual(ids(r.c.without([{ id: 'e' }])), 'e');

// The same message again completes nothing twice; the next one does its work.
assert.strictEqual(r.c.add('a\nb\nc\nd\ne', 1), false);
assert.strictEqual(r.asked.length, 5);
r.c.add('a', 2);
assert.strictEqual(r.asked.length, 6);

// More tasks while a batch is under way: still one reload, and a failure counts.
r = rig();
r.c.add('a\nb', 1);
r.c.add('b\nc', 2);
assert.strictEqual(r.asked.join(' '), 'a b c');
r.cbs.a(true); r.cbs.b(false); r.cbs.c(true);
assert.deepStrictEqual(r.settled, [false]);
r.c.add('b', 3);
r.cbs.b(true);
assert.deepStrictEqual(r.settled, [false, true]);

console.log('closes: all checks passed');
