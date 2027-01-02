// Tasks within tasks. To Todoist a subtask is a task with a parent, at any depth.
// The watch shows one level at a time: a list with this prefix and a task's id
// holds that task's subtasks.
var PREFIX = 'sub:';

function isLevel(listId) { return listId.indexOf(PREFIX) === 0; }
function parentOf(listId) { return listId.slice(PREFIX.length); }

// How many children each task has within `raw`: { id: number }.
function counts(raw) {
  var m = {};
  (raw || []).forEach(function (t) {
    if (t.parent_id) {
      var p = String(t.parent_id);
      m[p] = (m[p] || 0) + 1;
    }
  });
  return m;
}

// The children of one task, in Todoist's order.
function children(raw, parentId) {
  function order(t) { return Number(t.child_order !== undefined ? t.child_order : t.order) || 0; }
  return raw.map(function (t, i) { return { t: t, i: i }; })
    .filter(function (r) { return String(r.t.parent_id || '') === String(parentId); })
    .sort(function (a, b) { return (order(a.t) - order(b.t)) || (a.i - b.i); })
    .map(function (r) { return r.t; });
}

module.exports = { isLevel: isLevel, parentOf: parentOf, counts: counts, children: children };
