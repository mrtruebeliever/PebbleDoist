// Checks src/pkjs/due.js, and that the task list and the timeline pins use it.
// Run: node tools/test/test_due.js
process.env.TZ = 'Europe/Brussels';
var assert = require('assert');
var fs = require('fs');
var path = require('path');
var parseDue = require('../../src/pkjs/due').parseDue;

function local(due) {
  var p = parseDue(due);
  if (!p) { return null; }
  var d = p.when;
  function z(n) { return ('0' + n).slice(-2); }
  return d.getFullYear() + '-' + z(d.getMonth() + 1) + '-' + z(d.getDate()) + ' ' +
    z(d.getHours()) + ':' + z(d.getMinutes()) + (p.timed ? ' timed' : ' day');
}
assert.strictEqual(local({ date: '2026-12-23' }), '2026-12-23 00:00 day');
assert.strictEqual(local({ date: '2026-12-23T15:30:00' }), '2026-12-23 15:30 timed');
assert.strictEqual(local({ date: '2026-12-23T15:30:00.000000' }), '2026-12-23 15:30 timed');
assert.strictEqual(local({ date: '2026-12-23T14:30:00Z' }), '2026-12-23 15:30 timed');
assert.strictEqual(local({ date: '2026-07-23T14:30:00.000000Z' }), '2026-07-23 16:30 timed');
assert.strictEqual(local({ date: '2026-12-23T23:30:00Z' }), '2026-12-24 00:30 timed');
assert.strictEqual(local({ date: '2026-12-23T09:30:00-05:00' }), '2026-12-23 15:30 timed');
assert.strictEqual(local({ date: '2026-12-23', datetime: '2026-12-23T14:30:00Z' }), '2026-12-23 15:30 timed');
assert.strictEqual(local({ date: '2026-12-23T00:00:00' }), '2026-12-23 00:00 timed');
[null, undefined, {}, { date: '' }, { date: 'morgen' }].forEach(function (d) {
  assert.strictEqual(parseDue(d), null);
});

// The two functions in index.js, taken from the source and run on their own.
var src = fs.readFileSync(path.join(__dirname, '../../src/pkjs/index.js'), 'utf8');
function grab(name) {
  var i = src.indexOf('function ' + name + '(');
  assert(i >= 0, name + ' not found in index.js');
  return src.slice(i, src.indexOf('\n}\n', i) + 2);
}
var f = new Function('parseDue', 'getPageLang',
  /var DUE_MONTHS = \{[\s\S]*?\n\};/.exec(src)[0] + '\n' +
  /var TL_ALLDAY_HOUR = \d+;/.exec(src)[0] + '\n' +
  grab('localeFor') + grab('formatDue') + grab('taskPinTime') +
  'return { formatDue: formatDue, taskPinTime: taskPinTime };')(parseDue, function () { return 1; });
assert.strictEqual(f.formatDue({ date: '2026-12-23' }), '23 dec');
assert.strictEqual(f.formatDue({ date: '2026-12-23T15:30:00' }), '23 dec 15:30');
assert.strictEqual(f.formatDue({ date: '2026-12-23T15:30:00' }, 45), '23 dec 15:30-16:15');
assert.strictEqual(f.formatDue({ date: '2026-12-23T23:30:00' }, 60), '23 dec 23:30-00:30');
assert.strictEqual(f.formatDue({ date: '2026-12-23' }, 45), '23 dec');
assert.strictEqual(f.formatDue({ string: 'elke dag' }), 'elke dag');
assert.strictEqual(f.formatDue(null), '');
assert.strictEqual(f.taskPinTime({ due: { date: '2026-12-23' } }, true).toISOString(), '2026-12-23T07:00:00.000Z');
assert.strictEqual(f.taskPinTime({ due: { date: '2026-12-23T15:30:00' } }, true).toISOString(), '2026-12-23T14:30:00.000Z');
// Whole-day tasks turned off: only a task with a time still gets its pin.
assert.strictEqual(f.taskPinTime({ due: { date: '2026-12-23' } }, false), null);
assert.strictEqual(f.taskPinTime({ due: { date: '2026-12-23T15:30:00' } }, false).toISOString(), '2026-12-23T14:30:00.000Z');
assert.strictEqual(f.taskPinTime({}, true), null);
console.log('due: all checks passed');
