// Checks src/pkjs/projects.js (order of the project list) and
// src/pkjs/sections.js (which sections are folded).
// Run: node tools/test/test_lists.js
var assert = require('assert');
var store = {};
global.localStorage = {
  getItem: function (k) { return k in store ? store[k] : null; },
  setItem: function (k, v) { store[k] = String(v); }
};
var P = require('../../src/pkjs/projects');
var S = require('../../src/pkjs/sections');

function ids(l) { return l.map(function (p) { return p.id; }).join(' '); }

// --- Todoist's order: inbox first, subprojects under their parent ---
var raw = [
  { id: 'c', name: 'Werk', child_order: 3 },
  { id: 'b2', name: 'zolder', child_order: 2, parent_id: 'b' },
  { id: 'b', name: 'Huis', child_order: 1 },
  { id: 'in', name: 'Inbox', child_order: 9, inbox_project: true },
  { id: 'b1', name: 'Tuin', child_order: 1, parent_id: 'b' },
  { id: 'b11', name: 'Gras', child_order: 1, parent_id: 'b1' },
  { id: 'x', name: 'Los', child_order: 2, parent_id: 'gone' }
];
var order = P.todoistOrder(raw);
assert.strictEqual(ids(order), 'in b b1 b11 b2 x c');
assert.strictEqual(ids(P.todoistOrder([])), '');
// A parent loop must not hang or list anything twice.
assert.strictEqual(P.todoistOrder([{ id: '1', parent_id: '2' }, { id: '2', parent_id: '1' }]).length, 0);

// --- The three ways to sort ---
var sel = [
  { id: 'c', name: 'Werk', count: 2 }, { id: 'b2', name: 'zolder', count: 7 },
  { id: 'b', name: 'Huis', count: 2 }, { id: 'e', name: 'Één ding', count: 0 },
  { id: 'm', name: '🏠 Garage', count: 1 }
];
assert.strictEqual(ids(P.sortProjects(sel, P.SORT_TODOIST, order)), 'b b2 c e m');
assert.strictEqual(ids(P.sortProjects(sel, P.SORT_NAME, order)), 'e m b c b2');
assert.strictEqual(ids(P.sortProjects(sel, P.SORT_COUNT, order)), 'b2 b c m e');
// No order known yet: the list stays as it was.
assert.strictEqual(ids(P.sortProjects(sel, P.SORT_TODOIST, [])), 'c b2 b e m');
assert.strictEqual(sel[0].id, 'c');   // the input is left alone

// --- Folded sections ---
assert.strictEqual(S.isCollapsed('s1'), false);
S.setCollapsed('s1', 'p', true);
S.setCollapsed('s2', 'p', false);
S.setCollapsed('s3', 'q', true);
assert.strictEqual(S.isCollapsed('s1'), true);
S.setDefault(false);                       // saved again without a change: remembered ones stay
assert.strictEqual(S.isCollapsed('s1'), true);
S.prune('p', ['s2']);                      // s1 is gone from Todoist; another project is not touched
assert.strictEqual(S.isCollapsed('s1'), false);
assert.strictEqual(S.isCollapsed('s3'), true);
S.setDefault(true);                        // a new default counts for all of them
assert.strictEqual(S.isCollapsed('s2'), true);
S.setCollapsed('s2', 'p', false);
assert.strictEqual(S.isCollapsed('s2'), false);
assert.strictEqual(S.isCollapsed('new'), true);
store.SEC_STATE = 'broken';
assert.strictEqual(S.isCollapsed('s2'), true);
console.log('lists: all checks passed');
