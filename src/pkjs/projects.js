// The order of the project list, on the watch and on the settings page.
var SORT_TODOIST = 0;   // as arranged in Todoist itself
var SORT_NAME = 1;
var SORT_COUNT = 2;     // most open tasks first

function orderOf(p) {
  var v = Number(p.child_order !== undefined ? p.child_order : p.order);
  return isNaN(v) ? 0 : v;
}
function isInbox(p) { return !!(p.inbox_project || p.is_inbox_project); }

// Todoist's own order as [{id, name}]: the inbox first, then every project
// followed by its subprojects. /projects returns them in no promised order, and
// child_order only counts among the projects under the same parent.
function todoistOrder(raw) {
  var known = {}, under = {}, out = [], seen = {};
  (raw || []).forEach(function (p) { known[String(p.id)] = true; });
  (raw || []).forEach(function (p, i) {
    var parent = p.parent_id ? String(p.parent_id) : '';
    if (!known[parent]) { parent = ''; }   // a parent we can't see: treat it as top level
    (under[parent] = under[parent] || []).push({ p: p, i: i });
  });
  function walk(parent) {
    (under[parent] || []).sort(function (a, b) {
      if (isInbox(a.p) !== isInbox(b.p)) { return isInbox(a.p) ? -1 : 1; }
      return (orderOf(a.p) - orderOf(b.p)) || (a.i - b.i);
    }).forEach(function (e) {
      var id = String(e.p.id);
      if (seen[id]) { return; }
      seen[id] = true;
      out.push({ id: id, name: String(e.p.name) });
      walk(id);
    });
  }
  walk('');
  return out;
}

// What a name sorts by: no case, no accents, no emoji in front.
function nameKey(name) {
  var s = String(name).toLowerCase();
  if (s.normalize) { s = s.normalize('NFD').replace(/[\u0300-\u036f]/g, ''); }
  return s.replace(/^[\s\u2000-\u2bff\ufe0f\ud800-\udfff]+/, '') || s;
}

// Returns `list` ([{id, name, count}]) in the order of `mode`. `order` is the
// last known result of todoistOrder; projects missing from it go last, as they
// came.
function sortProjects(list, mode, order) {
  var rank = {};
  (order || []).forEach(function (p, i) { rank[p.id] = i; });
  return list.map(function (p, i) {
    return { p: p, k: nameKey(p.name), r: (p.id in rank) ? rank[p.id] : (order || []).length + i };
  }).sort(function (a, b) {
    if (mode === SORT_NAME && a.k !== b.k) { return a.k < b.k ? -1 : 1; }
    if (mode === SORT_COUNT && (a.p.count || 0) !== (b.p.count || 0)) {
      return (b.p.count || 0) - (a.p.count || 0);
    }
    return a.r - b.r;
  }).map(function (e) { return e.p; });
}

module.exports = {
  SORT_TODOIST: SORT_TODOIST, SORT_NAME: SORT_NAME, SORT_COUNT: SORT_COUNT,
  todoistOrder: todoistOrder, sortProjects: sortProjects
};
