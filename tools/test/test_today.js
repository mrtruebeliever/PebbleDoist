// Checks src/pkjs/today.js: order of the Today list, and the times for the watch.
// Run: node tools/test/test_today.js
process.env.TZ = 'Europe/Brussels';
var assert = require('assert');
var today = require('../../src/pkjs/today');

var now = new Date(2026, 11, 28, 14, 10);
function t(name, date, extra) {
  var o = { content: name, due: date ? { date: date } : null, day_order: -1, duration: null };
  Object.keys(extra || {}).forEach(function (k) { o[k] = extra[k]; });
  return o;
}
function names(list) { return list.map(function (x) { return x.content; }).join(' '); }

var raw = [
  t('groceries', '2026-12-28', { day_order: 5 }),
  t('dentist', '2026-12-28T15:00:00'),
  t('stretch', '2026-12-28', { day_order: 2 }),
  t('report', '2026-12-28T13:00:00Z'),            // 14:00 here
  t('invoice', '2026-12-26'),
  t('standup', '2026-12-28T09:00:00.000000'),
  t('late', '2026-12-27T23:30:00'),
  t('older', '2026-12-20T08:00:00'),
  t('abroad', '2026-12-28T23:30:00Z')             // already tomorrow here
];
assert.strictEqual(names(today.arrange(raw, now, 64)),
  'older invoice late standup report dentist stretch groceries abroad');
assert.strictEqual(raw[0].content, 'groceries', 'the list passed in stays as it was');

// Same moment, same order: as Todoist sent them.
assert.strictEqual(names(today.arrange([t('b', '2026-12-28T09:00:00'), t('a', '2026-12-28T09:00:00')], now, 64)), 'b a');
assert.strictEqual(names(today.arrange([t('b', '2026-12-28', { day_order: undefined }), t('a', '2026-12-28')], now, 64)), 'a b');

// Too many: the longest overdue make way, never today's own tasks.
assert.strictEqual(names(today.arrange(raw, now, 7)), 'late standup report dentist stretch groceries abroad');
assert.strictEqual(today.arrange(raw, now, 2).length, 6);

// The day the clock goes back has 25 hours.
var dst = new Date(2026, 9, 25, 12, 0);
assert.strictEqual(names(today.arrange([t('day', '2026-10-25'), t('evening', '2026-10-25T23:30:00')], dst, 64)), 'evening day');

function time(date, duration) { return today.timeOf({ due: date ? { date: date } : null, duration: duration }); }
var start = Date.UTC(2026, 11, 28, 13, 0) / 1000;
assert.deepStrictEqual(time('2026-12-28T14:00:00', { amount: 30, unit: 'minute' }), { start: start, minutes: 30 });
assert.deepStrictEqual(time('2026-12-28T13:00:00Z', null), { start: start, minutes: 0 });
assert.deepStrictEqual(time('2026-12-28T14:00:00', { amount: 2, unit: 'day' }), { start: start, minutes: 0 });
assert.deepStrictEqual(time('2026-12-28', { amount: 1, unit: 'day' }), { start: start - 14 * 3600 });
assert.strictEqual(time(null, null), null);
console.log('today: all checks passed');
