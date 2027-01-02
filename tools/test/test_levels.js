// Checks src/pkjs/levels.js (tasks within tasks), and how src/pkjs/index.js sends
// those levels to the watch, against a small stand-in for Todoist and the watch.
// Run: node tools/test/test_levels.js
var assert = require('assert');
var Module = require('module');
var levels = require('../../src/pkjs/levels');

// --- levels.js ---
var raw = [
  { id: 'shop', content: 'Boodschappen' },
  { id: 'veg', content: 'Groenten', parent_id: 'shop', child_order: 2 },
  { id: 'milk', content: 'Melk', parent_id: 'shop', child_order: 1 },
  { id: 'leek', content: 'Prei', parent_id: 'veg', child_order: 1 },
  { id: 'car', content: 'Auto wassen' }
].map(function (t) { t.project_id = 'p1'; return t; });
function ids(l) { return l.map(function (t) { return t.id; }).join(' '); }
assert.deepStrictEqual(levels.counts(raw), { shop: 2, veg: 1 });
assert.deepStrictEqual(levels.counts(null), {});
assert.strictEqual(ids(levels.children(raw, 'shop')), 'milk veg');
assert.strictEqual(ids(levels.children(raw, 'veg')), 'leek');
assert.strictEqual(ids(levels.children(raw, 'car')), '');
assert.strictEqual(levels.isLevel('sub:shop'), true);
assert.strictEqual(levels.isLevel('label:sub:x'), false);
assert.strictEqual(levels.parentOf('sub:shop'), 'shop');

// --- index.js ---
var store = { TOKEN: 't', SEL: JSON.stringify([{ id: 'p1', name: 'Huis' }]), PROJECT_SORT: '1' };
var handlers = {}, sent = [], asked = [], held = null;
var db = { tasks: raw.slice(), todayIds: ['shop'], subtaskFilterFails: false, pageSize: 200, down: false };
global.localStorage = {
  getItem: function (k) { return k in store ? store[k] : null; },
  setItem: function (k, v) { store[k] = String(v); }, removeItem: function (k) { delete store[k]; }
};
global.Pebble = {
  addEventListener: function (n, f) { handlers[n] = f; },
  sendAppMessage: function (m, ok) { sent.push(m); if (ok) { setImmediate(ok); } }
};
function answer(method, path) {
  if (db.down) { return null; }
  function paged(list) {
    var from = Number((path.match(/cursor=(\d+)/) || [0, 0])[1]), to = from + db.pageSize;
    return { results: list.slice(from, to), next_cursor: to < list.length ? String(to) : null };
  }
  if (method === 'POST' && /\/close$/.test(path)) {
    var gone = path.split('/')[2];
    db.tasks = db.tasks.filter(function (t) { return t.id !== gone; });
    return {};
  }
  if (/filter\?query=subtask/.test(path)) {
    return db.subtaskFilterFails ? null : paged(db.tasks.filter(function (t) { return t.parent_id; }));
  }
  if (/filter\?query=/.test(path)) {
    return paged(db.tasks.filter(function (t) { return db.todayIds.indexOf(t.id) >= 0; }));
  }
  if (/^\/tasks\?project_id=/.test(path)) { return paged(db.tasks); }
  if (/^\/sections/.test(path)) { return { results: [] }; }
  if (/^\/tasks\/\w+$/.test(path)) {
    return db.tasks.filter(function (t) { return t.id === path.split('/')[2]; })[0] || null;
  }
  return null;
}
global.XMLHttpRequest = function () {
  var x = this;
  x.open = function (m, url) { x.m = m; x.p = url.replace(/^.*\/api\/v1/, ''); };
  x.setRequestHeader = function () {};
  x.send = function () {
    asked.push(x.m + ' ' + x.p);
    function reply() {
      var a = answer(x.m, x.p);
      x.status = a ? 200 : 500;
      x.responseText = a ? JSON.stringify(a) : '';
      x.onload();
    }
    if (held) { held.push(reply); } else { setImmediate(reply); }
  };
};
var keys = new Proxy({}, { get: function (t, k) { return k; } });
var load = Module._load;
Module._load = function (name) {
  if (name === 'message_keys') { return keys; }
  if (name === '@rebble/clay') { return function () {}; }
  return load.apply(this, arguments);
};
console.log = (function (log) { return function (s) { if (/checks passed/.test(s)) { log(s); } }; })(console.log);
require('../../src/pkjs/index');

function idle(cb) { setTimeout(cb, 40); }
// What the watch makes of the messages: the last list it got, as "title:subtasks".
function lastList() {
  var out = null;
  sent.forEach(function (m) {
    if (m.TASK_COUNT !== undefined) { out = { id: m.PROJECT_ID, rows: [], n: m.TASK_COUNT }; }
    if (m.TASK_INDEX !== undefined) { out.rows[m.TASK_INDEX] = m.TASK_TITLE + ':' + (m.TASK_SUBCOUNT || 0); }
  });
  return out && out.id + ' ' + out.n + ' ' + out.rows.join(',');
}
function heads() { return sent.filter(function (m) { return m.TASK_COUNT !== undefined; }).length; }
function ask(payload, cb) { sent = []; asked = []; handlers.appmessage({ payload: payload }); idle(cb); }
function open(id, cb) { ask({ REQUEST_TASKS: 1, PROJECT_ID: id }, cb); }

var steps = [
  function (next) { open('p1', function () {                // a project: top level, with counts
    assert.strictEqual(lastList(), 'p1 2 Boodschappen:2,Auto wassen:0'); next(); }); },
  function (next) { open('sub:shop', function () {          // down, known already: sent once
    assert.strictEqual(lastList(), 'sub:shop 2 Melk:0,Groenten:1');
    assert.strictEqual(heads(), 1); next(); }); },
  function (next) { open('sub:veg', function () {
    assert.strictEqual(lastList(), 'sub:veg 1 Prei:0'); next(); }); },
  function (next) {                                          // back up, before Todoist answers
    held = []; open('p1', function () {
      assert.strictEqual(lastList(), 'p1 2 Boodschappen:2,Auto wassen:0');
      var h = held; held = null; h.forEach(function (f) { f(); }); idle(next); }); },
  function (next) {                                          // changed elsewhere: sent again
    db.tasks = db.tasks.concat([{ id: 'egg', content: 'Eieren', parent_id: 'shop', child_order: 3, project_id: 'p1' }]);
    open('sub:shop', function () {
      assert.strictEqual(lastList(), 'sub:shop 3 Melk:0,Groenten:1,Eieren:0');
      assert.strictEqual(heads(), 2); next(); }); },
  function (next) { ask({ CLOSE_TASK: 'milk', CLOSE_SEQ: 1 }, function () {   // and gone for good
    assert.strictEqual(lastList(), 'sub:shop 2 Groenten:1,Eieren:0');
    open('p1', function () { assert.strictEqual(lastList(), 'p1 2 Boodschappen:2,Auto wassen:0'); next(); }); }); },
  function (next) { open('today', function () {             // its subtasks are not due today themselves
    assert.strictEqual(lastList(), 'today 1 Huis · Boodschappen:2'); next(); }); },
  function (next) {                                          // without that filter: what we know
    db.subtaskFilterFails = true;
    open('label:x', function () { assert.strictEqual(lastList(), 'label:x 1 Huis · Boodschappen:2');
      db.subtaskFilterFails = false; next(); }); },
  function (next) { ask({ REQUEST_TASK_DETAIL: 'shop' }, function () {
    var subs = sent.filter(function (m) { return m.SUB_INDEX !== undefined; });
    assert.strictEqual(subs.map(function (m) { return m.SUB_TITLE + ':' + (m.TASK_SUBCOUNT || 0); }).join(), 'Groenten:1,Eieren:0');
    next(); }); },
  function (next) {                                          // more than one page
    db.pageSize = 2;
    ask({ DELETE_TASK: 'none' }, function () { open('p1', function () {
      assert.strictEqual(lastList(), 'p1 2 Boodschappen:2,Auto wassen:0');
      db.pageSize = 200; next(); }); }); },
  function (next) {                                          // no connection: what we have, or say so
    db.down = true;
    open('sub:shop', function () {
      assert.strictEqual(lastList(), 'sub:shop 2 Groenten:1,Eieren:0');
      assert.ok(!sent.some(function (m) { return m.LOAD_STATE === 2; }));
      open('sub:unknown', function () {
        assert.strictEqual(sent[sent.length - 1].LOAD_STATE, 2); db.down = false; next(); }); }); }
];
(function run() {
  var s = steps.shift();
  if (s) { s(run); } else { console.log('levels: all checks passed'); process.exit(0); }
})();
