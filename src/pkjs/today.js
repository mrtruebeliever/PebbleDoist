// The Today list as a day plan: what is overdue first, then today's tasks with a
// time in the order they start, then today's tasks without one.
var parseDue = require('./due').parseDue;

// Length of a task in minutes; 0 when Todoist has none for it, or one in days.
function minutesOf(task) {
  var d = task.duration;
  var n = (d && d.unit === 'minute') ? Math.round(Number(d.amount)) : 0;
  return n > 0 ? Math.min(n, 1440) : 0;
}

var OVERDUE = 0, TIMED = 1, WHOLE_DAY = 2, OTHER = 3;

// Sorts raw Todoist tasks as described above, for the day `now` is in. When there
// are more than `max`, the tasks longest overdue are the first to go: a pile of
// those must not push today itself off the watch.
function arrange(raw, now, max) {
  var from = new Date(now.getFullYear(), now.getMonth(), now.getDate()).getTime();
  var to = new Date(now.getFullYear(), now.getMonth(), now.getDate() + 1).getTime();
  var rows = raw.map(function (t, i) {
    var due = parseDue(t.due);
    var at = due ? due.when.getTime() : 0;
    var group = (!due || at >= to) ? OTHER : at < from ? OVERDUE : due.timed ? TIMED : WHOLE_DAY;
    return { t: t, i: i, at: at, group: group, order: Number(t.day_order) || 0 };
  });
  rows.sort(function (a, b) {
    return (a.group - b.group) || (a.at - b.at) || (a.order - b.order) || (a.i - b.i);
  });
  var overdue = rows.filter(function (r) { return r.group === OVERDUE; }).length;
  var drop = Math.min(overdue, Math.max(0, rows.length - max));
  return rows.slice(drop).map(function (r) { return r.t; });
}

// What the watch needs to follow the clock by itself: { start, minutes }, with the
// start in seconds since 1970 and minutes left out for a whole-day task. Null
// without a usable date.
function timeOf(task) {
  var due = parseDue(task.due);
  if (!due) { return null; }
  var time = { start: Math.floor(due.when.getTime() / 1000) };
  if (due.timed) { time.minutes = minutesOf(task); }
  return time;
}

module.exports = { arrange: arrange, timeOf: timeOf, minutesOf: minutesOf };
