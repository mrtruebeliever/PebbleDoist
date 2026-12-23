// Reading a Todoist `due` object. API v1 puts everything in `due.date`:
//   "2026-12-23"                  the whole day
//   "2026-12-23T15:30:00[.ffff]"  floating: that time wherever the user is
//   "2026-12-23T14:30:00Z"        a fixed moment (with due.timezone set)
// `due.datetime` is what the older REST API used; it is still honoured.

// Returns { when: Date (local), timed: bool }, or null without a usable date.
// A whole-day date is given at local midnight.
function parseDue(due) {
  if (!due) { return null; }
  var s = String(due.datetime || due.date || '');
  var m = /^(\d{4})-(\d{2})-(\d{2})(?:T(\d{2}):(\d{2})(?::(\d{2}))?(?:\.\d+)?(Z|[+-]\d{2}:?\d{2})?)?$/.exec(s);
  if (!m) { return null; }
  var y = +m[1], mo = m[2] - 1, d = +m[3], h = +(m[4] || 0), mi = +(m[5] || 0), sec = +(m[6] || 0);
  var when;
  if (m[7]) {
    var off = 0;  // minutes east of UTC
    if (m[7] !== 'Z') {
      var z = m[7].replace(':', '');
      off = (z.charAt(0) === '-' ? -1 : 1) * (z.substr(1, 2) * 60 + +z.substr(3, 2));
    }
    when = new Date(Date.UTC(y, mo, d, h, mi, sec) - off * 60000);
  } else {
    // Built from its parts: engines disagree on whether a string without a
    // zone means local time or UTC.
    when = new Date(y, mo, d, h, mi, sec);
  }
  return { when: when, timed: m[4] !== undefined };
}

module.exports = { parseDue: parseDue };
