// Which sections are folded. Kept on the phone: a section the user folded or
// unfolded on the watch keeps that state, any other follows the setting.
var KEY_STATE = 'SEC_STATE';      // { sectionId: { p: projectId, c: 0 | 1 } }
var KEY_DEFAULT = 'SEC_DEFAULT';  // '1' = folded

function load() {
  try { return JSON.parse(localStorage.getItem(KEY_STATE) || '{}') || {}; }
  catch (e) { return {}; }
}
function save(m) { localStorage.setItem(KEY_STATE, JSON.stringify(m)); }

function getDefault() { return localStorage.getItem(KEY_DEFAULT) === '1'; }

// A new default is meant for every section, so it also drops what was remembered.
function setDefault(collapsed) {
  if (collapsed === getDefault()) { return; }
  localStorage.setItem(KEY_DEFAULT, collapsed ? '1' : '0');
  save({});
}

function isCollapsed(id) {
  var e = load()[id];
  return e ? !!e.c : getDefault();
}

function setCollapsed(id, projectId, collapsed) {
  if (!id) { return; }
  var m = load();
  m[id] = { p: projectId, c: collapsed ? 1 : 0 };
  save(m);
}

// Forgets the sections of a project that no longer exist. `ids`: all it has now.
function prune(projectId, ids) {
  var m = load(), changed = false;
  Object.keys(m).forEach(function (id) {
    if (m[id].p === projectId && ids.indexOf(id) < 0) { delete m[id]; changed = true; }
  });
  if (changed) { save(m); }
}

module.exports = {
  getDefault: getDefault, setDefault: setDefault,
  isCollapsed: isCollapsed, setCollapsed: setCollapsed, prune: prune
};
