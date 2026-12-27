// Completing tasks in Todoist, several at once. Todoist takes them one request
// at a time, so a batch from the watch is spread over a few requests side by side.
var AT_ONCE = 4;

// close(id, cb(ok)): completes one task in Todoist.
// settled(allOk): nothing is under way any more; time to load the lists again.
function create(close, settled) {
  var queue = [];
  var busy = 0;
  var allOk = true;
  var going = {};      // ids that are queued or under way
  var lastSeq = null;

  function next() {
    while (busy < AT_ONCE && queue.length) { start(queue.shift()); }
    if (busy === 0 && !queue.length) {
      var ok = allOk;
      allOk = true;
      settled(ok);
    }
  }
  function start(id) {
    busy++;
    close(id, function (ok) {
      busy--;
      delete going[id];
      if (!ok) { allOk = false; }
      next();
    });
  }

  return {
    // `joined`: ids separated by '\n'. `seq` numbers the watch's messages: it
    // sends one again when it got no confirmation, though it may have arrived,
    // and completing a recurring task twice would skip an occurrence. Returns
    // false for such a repeat.
    add: function (joined, seq) {
      if (seq !== undefined && seq === lastSeq) { return false; }
      lastSeq = seq;
      String(joined).split('\n').forEach(function (id) {
        if (id && !going[id]) { going[id] = true; queue.push(id); }
      });
      next();
      return true;
    },
    // The tasks of `raw` that are not on their way out. Null (failed) stays null.
    without: function (raw) {
      return raw && raw.filter(function (t) { return !going[String(t.id)]; });
    }
  };
}

module.exports = { create: create };
