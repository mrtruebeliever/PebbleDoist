var Clay = require('@rebble/clay');
var buildConfig = require('./i18n').buildConfig;
var keys = require('message_keys');
var parseDue = require('./due').parseDue;
var projects = require('./projects');
var sectionState = require('./sections');
var closes = require('./closes');
var today = require('./today');
var levels = require('./levels');

// LANG stores the raw setting: '255' = Automatic (follow watch locale), or '0'..'4'.
function getLangRaw() { var v = localStorage.getItem('LANG'); return (v == null || v === '') ? '255' : v; }
// Language to render the settings page in (Automatic falls back to English).
function getPageLang() { var r = parseInt(getLangRaw(), 10); return (r >= 0 && r < 5) ? r : 0; }

// Clay is driven manually so the settings page can be rebuilt with the live
// project list (and language) each time it opens (autoHandleEvents:false).
var clay = new Clay(buildConfig(getPageLang(), null, { langRaw: getLangRaw() }), null,
  { autoHandleEvents: false });

// Todoist unified API v1 (the old REST v2 base returns HTTP 410 Gone).
var API_BASE = 'https://api.todoist.com/api/v1';

// Load states (mirror data.h).
var LOAD_LOADING = 0;
var LOAD_OK = 1;
var LOAD_ERROR = 2;
var LOAD_UNCONFIGURED = 3;

var MAX_PROJECTS = 16;
var MAX_TASKS = 64;
var MAX_SUBTASKS = 24;   // mirrors data.h
var MAX_SECTIONS = 16;   // mirrors data.h
var TODAY_ID = 'today';

// What the watch is currently showing (for reloads). `detailId` is the task whose
// detail view is open, or '' — the watch sets it on open and clears it on close,
// so a subtask change can refresh that view too.
var current = { projectId: '', detailId: '' };

// The lists as they last came from Todoist, so that going into a task's subtasks
// and back again does not have to wait: { listId: { tasks, sections, subs } }.
// Forgotten as soon as anything changes. `lists[projectId].tasks` holds every open
// task of a project, the subtasks at any depth included.
var lists = {};
var listsAge = 0;       // goes up when they are forgotten
var projectOf = {};     // task id -> project id, of every task seen

function forgetLists() { lists = {}; listsAge++; }
function noteProjects(raw) {
  raw.forEach(function (t) { projectOf[String(t.id)] = String(t.project_id || ''); });
}

// Each load of a list or of a detail view gets a number. When a newer one starts,
// the older stops, so the watch never receives two of them mixed together.
var listLoad = 0;
var detailLoad = 0;

// --- Persisted phone-side state ---------------------------------------------

function getToken() { return (localStorage.getItem('TOKEN') || '').trim(); }

function getSel() {
  try { return JSON.parse(localStorage.getItem('SEL') || '[]'); }
  catch (e) { return []; }
}

function getAllProjects() {
  try { return JSON.parse(localStorage.getItem('ALL_PROJECTS') || '[]'); }
  catch (e) { return []; }
}

// Task-list text size: 0=small, 1=medium, 2=large, 3=follow the watch (default;
// mirrors config.h).
function getFontSize() {
  var v = parseInt(localStorage.getItem('FONT_SIZE'), 10);
  return (v >= 0 && v <= 3) ? v : 3;
}

// Quick-complete: Select on a task completes it. Default off.
function getQuickComplete() { return localStorage.getItem('QUICK_COMPLETE') === '1'; }
// Background on the watch: 0=light (default), 1=dark, 2=as the watch (mirrors appearance.h).
function getBackground() { return parseInt(localStorage.getItem('BACKGROUND'), 10) || 0; }
function getDoneSound() { return localStorage.getItem('DONE_SOUND') === '1'; }
// Today opens at the current task rather than at the top. Default off.
function getJumpNow() { return localStorage.getItem('JUMP_NOW') === '1'; }

// Order of the project list (see projects.js). Default: as in Todoist.
function getProjectSort() {
  var v = parseInt(localStorage.getItem('PROJECT_SORT'), 10);
  return (v >= 0 && v <= 2) ? v : projects.SORT_TODOIST;
}
// All projects as Todoist last ordered them. Separate from ALL_PROJECTS, which
// has to stay in the order the open settings page was built with.
function getTodoistOrder() {
  try { return JSON.parse(localStorage.getItem('PROJ_ORDER') || '[]'); }
  catch (e) { return []; }
}

function getStartView() { return parseInt(localStorage.getItem('START_VIEW') || '0', 10) || 0; }
function getDefId() { return localStorage.getItem('DEF_ID') || ''; }
function getDefName() { return localStorage.getItem('DEF_NAME') || ''; }

function selNameById(id) {
  var sel = getSel();
  for (var i = 0; i < sel.length; i++) { if (sel[i].id === id) return sel[i].name; }
  return '';
}

// --- HTTP (Todoist API v1, Bearer auth) -------------------------------------

// Generic request; cb(ok, status, data).
function request(method, path, body, cb) {
  var xhr = new XMLHttpRequest();
  xhr.open(method, API_BASE + path);
  xhr.setRequestHeader('Authorization', 'Bearer ' + getToken());
  if (body) { xhr.setRequestHeader('Content-Type', 'application/json'); }
  xhr.timeout = 15000;
  xhr.onload = function () {
    var ok = (xhr.status >= 200 && xhr.status < 300);
    var data = null;
    try { data = xhr.responseText ? JSON.parse(xhr.responseText) : null; } catch (e) {}
    if (!ok) { console.log(method + ' ' + path + ' -> ' + xhr.status); }
    cb(ok, xhr.status, data);
  };
  xhr.onerror = function () { console.log(method + ' failed ' + path); cb(false, 0, null); };
  xhr.ontimeout = function () { console.log(method + ' timeout ' + path); cb(false, 0, null); };
  xhr.send(body ? JSON.stringify(body) : null);
}

// v1 list endpoints may return a bare array or a { results: [...] } envelope.
function asList(data) {
  if (Array.isArray(data)) return data;
  if (data && Array.isArray(data.results)) return data.results;
  return [];
}

// GET a list endpoint; cb(listOrNull) — null means the request failed.
function apiGetList(path, cb) {
  request('GET', path, null, function (ok, status, data) {
    cb(ok ? asList(data) : null);
  });
}

// The same for a list that may be longer than one page of 200; cb(listOrNull).
// A list that is not complete counts as failed: the number of subtasks depends on it.
var MAX_PAGES = 10;
function apiGetAll(path, cb) {
  var all = [];
  function page(cursor, left) {
    request('GET', path + (cursor ? '&cursor=' + encodeURIComponent(cursor) : ''), null,
      function (ok, status, data) {
        if (!ok) { cb(null); return; }
        all = all.concat(asList(data));
        var more = data && data.next_cursor;
        if (more && left > 1) { page(more, left - 1); } else { cb(more ? null : all); }
      });
  }
  page('', MAX_PAGES);
}

function fetchProjectTasks(projectId, cb) {
  apiGetAll('/tasks?project_id=' + encodeURIComponent(projectId) + '&limit=200', cb);
}

// POST with optional JSON body; cb(ok, data).
function apiPost(path, body, cb) {
  request('POST', path, body, function (ok, status, data) { cb(ok, data); });
}

// Fetches all projects and remembers Todoist's order; cb(listOrNull).
function fetchProjects(cb) {
  apiGetList('/projects?limit=200', function (raw) {
    if (raw === null) { cb(null); return; }
    var order = projects.todoistOrder(raw);
    localStorage.setItem('PROJ_ORDER', JSON.stringify(order));
    cb(order);
  });
}

// Fetches the "today | overdue" tasks, tolerant of either v1 filter form.
function getTodayTasks(cb) {
  var q = encodeURIComponent('today | overdue');
  request('GET', '/tasks/filter?query=' + q + '&limit=200', null, function (ok, status, data) {
    if (ok) { cb(asList(data)); return; }
    // Fall back to the query-param form if the dedicated filter path isn't there.
    request('GET', '/tasks?filter=' + q + '&limit=200', null, function (ok2, s2, d2) {
      cb(ok2 ? asList(d2) : null);
    });
  });
}

// --- AppMessage senders ------------------------------------------------------

function sendLoad(state) {
  var msg = {};
  msg[keys.LOAD_STATE] = state;
  Pebble.sendAppMessage(msg);
}

// Sends one record of a list, trying again if the watch missed it: it only shows
// a refreshed list once every record is in.
function sendRecord(msg, what, done) {
  var tries = 3;
  function attempt() {
    Pebble.sendAppMessage(msg, done, function () {
      console.log(what + ' send failed');
      if (--tries > 0) { attempt(); } else { done(); }
    });
  }
  attempt();
}

// Streams the project list one message at a time, advancing on each ACK.
// `todayCount` (null if unknown) rides along for the launcher glance.
function streamProjects(list, todayCount) {
  var count = Math.min(list.length, MAX_PROJECTS);
  var head = {};
  head[keys.PROJ_COUNT] = count;
  head[keys.LOAD_STATE] = LOAD_OK;
  if (todayCount !== null) { head[keys.TODAY_COUNT] = todayCount; }
  Pebble.sendAppMessage(head, function () {
    var i = 0;
    function next() {
      if (i >= count) return;
      var p = list[i];
      var msg = {};
      msg[keys.PROJ_INDEX] = i;
      msg[keys.PROJ_ID] = String(p.id);
      msg[keys.PROJ_NAME] = String(p.name).substring(0, 31);
      msg[keys.PROJ_TASKCOUNT] = p.count || 0;
      Pebble.sendAppMessage(msg, function () { i++; next(); },
        function () { console.log('proj ' + i + ' send failed'); i++; next(); });
    }
    next();
  }, function () { console.log('proj head send failed'); });
}

// Streams the task list `listId` one message at a time, advancing on each ACK,
// until a newer load than `load` takes over.
// `todayCount` is set only for the Vandaag list, so the glance follows it.
// `sections` ([{id, name}], project lists only) rides on the head, with a 0 or 1
// per section for folded; each task then carries its 1-based index into it, or
// nothing when it has no section.
function streamTasks(load, listId, tasks, todayCount, sections) {
  var count = Math.min(tasks.length, MAX_TASKS);
  var head = {};
  head[keys.TASK_COUNT] = count;
  head[keys.PROJECT_ID] = listId;
  head[keys.LOAD_STATE] = LOAD_OK;
  if (todayCount !== undefined) { head[keys.TODAY_COUNT] = todayCount; }
  if (sections && sections.length) {
    head[keys.TASK_SECTIONS] = sections.map(function (s) {
      return s.name.replace(/\n/g, ' ').substring(0, 31);
    }).join('\n');
    head[keys.SECTION_IDS] = sections.map(function (s) { return s.id; }).join('\n');
    head[keys.SECTION_STATES] = sections.map(function (s) {
      return sectionState.isCollapsed(s.id) ? '1' : '0';
    }).join('');
  }
  Pebble.sendAppMessage(head, function () {
    var i = 0;
    function next() {
      if (i >= count || load !== listLoad) return;
      var t = tasks[i];
      var msg = {};
      msg[keys.TASK_INDEX] = i;
      msg[keys.TASK_ID] = String(t.id);
      msg[keys.TASK_TITLE] = String(t.title).substring(0, 127);
      msg[keys.TASK_DUE] = String(t.due || '').substring(0, 31);
      msg[keys.TASK_DONE] = t.done ? 1 : 0;
      if (t.sub) { msg[keys.TASK_SUBCOUNT] = t.sub; }   // omitted when 0 (the watch's default)
      if (t.section) { msg[keys.TASK_SECTION] = t.section; }
      if (t.time) {   // Today only; no minutes = the whole day
        msg[keys.TASK_START] = t.time.start;
        if (t.time.minutes !== undefined) { msg[keys.TASK_MINUTES] = t.time.minutes; }
      }
      sendRecord(msg, 'task ' + i, function () { i++; next(); });
    }
    next();
  }, function () { console.log('task head send failed'); });
}

var MAX_LABELS = 32;

// Streams the label list one message at a time, advancing on each ACK.
function streamLabels(names) {
  var count = Math.min(names.length, MAX_LABELS);
  var head = {};
  head[keys.LABEL_COUNT] = count;
  head[keys.LOAD_STATE] = LOAD_OK;
  Pebble.sendAppMessage(head, function () {
    var i = 0;
    function next() {
      if (i >= count) return;
      var msg = {};
      msg[keys.LABEL_INDEX] = i;
      msg[keys.LABEL_NAME] = String(names[i]).substring(0, 31);
      Pebble.sendAppMessage(msg, function () { i++; next(); },
        function () { console.log('label ' + i + ' send failed'); i++; next(); });
    }
    next();
  }, function () { console.log('label head send failed'); });
}

// --- Loads -------------------------------------------------------------------

// Fetches a task count for each selected project, then streams the project list.
function loadProjects() {
  var token = getToken();
  var sel = getSel();
  console.log('loadProjects: tokenLen=' + token.length + ' selCount=' + sel.length);
  if (!token || sel.length === 0) { sendLoad(LOAD_UNCONFIGURED); return; }
  sendLoad(LOAD_LOADING);

  var out = [];
  var failures = 0;
  var i = 0;
  var age = listsAge;
  // Todoist's order can change at any time, so it is fetched alongside the
  // counts; if that fails the last known order is used.
  var sort = getProjectSort();
  var pending = 1;
  function finish() {
    if (--pending > 0) { return; }
    // One more request for the Vandaag count the launcher glance shows.
    getTodayTasks(function (today) {
      streamProjects(projects.sortProjects(out, sort, getTodoistOrder()), today ? today.length : null);
    });
  }
  if (sort === projects.SORT_TODOIST) { pending++; fetchProjects(finish); }
  function step() {
    if (i >= sel.length) {
      if (out.length === 0 && failures > 0) { sendLoad(LOAD_ERROR); return; }
      finish();
      return;
    }
    var p = sel[i];
    apiGetList('/tasks?project_id=' + encodeURIComponent(p.id) + '&limit=200', function (tasks) {
      if (tasks === null) { failures++; }
      else if (tasks.length < 200 && age === listsAge && !lists[p.id]) {
        noteProjects(tasks);
        lists[p.id] = { tasks: tasks };   // no sections: for the subtasks only
      }
      out.push({ id: p.id, name: p.name, count: tasks ? topLevelCount(tasks) : 0 });
      i++;
      step();
    });
  }
  step();
}

// Short month names per UI language. ASCII-only except the é that Pebble's GOTHIC
// font is known to render; avoids the pkjs runtime's unreliable Intl support.
var DUE_MONTHS = {
  en: ['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'],
  nl: ['jan','feb','mrt','apr','mei','jun','jul','aug','sep','okt','nov','dec'],
  fr: ['janv','févr','mars','avr','mai','juin','juil','aout','sept','oct','nov','déc'],
  de: ['Jan','Feb','Mrz','Apr','Mai','Jun','Jul','Aug','Sep','Okt','Nov','Dez'],
  es: ['ene','feb','mar','abr','may','jun','jul','ago','sep','oct','nov','dic']
};
function localeFor(langIdx) { return ['en','nl','fr','de','es'][langIdx] || 'en'; }

// Compact human-readable due label from a Todoist task's `due` object; '' if none.
// With `minutes`, the time it ends is added.
function formatDue(due, minutes) {
  if (!due) { return ''; }
  var mon = DUE_MONTHS[localeFor(getPageLang())] || DUE_MONTHS.en;
  function dm(d, mIdx) { return d + ' ' + (mon[mIdx] || ''); }
  function hm(d) { return ('0' + d.getHours()).slice(-2) + ':' + ('0' + d.getMinutes()).slice(-2); }
  var parsed = parseDue(due);
  if (parsed) {
    var dt = parsed.when;
    var label = dm(dt.getDate(), dt.getMonth());
    if (!parsed.timed) { return label; }
    label += ' ' + hm(dt);
    return minutes ? label + '-' + hm(new Date(dt.getTime() + minutes * 60000)) : label;
  }
  return String(due.string || '');
}

// Counts only top-level tasks, so a project's badge matches the rows shown.
function topLevelCount(raw) {
  var n = 0;
  (raw || []).forEach(function (t) { if (!t.parent_id) { n++; } });
  return n;
}

// Maps Todoist task objects to the small {id,title,done,due,sub} the watch needs.
// `counts` has the number of open subtasks per task (see levels.js).
// `prefixProject` adds "Project · " for the mixed Vandaag view. `dropChildren`
// leaves subtasks out of the list — they have a list of their own.
// The cross-project views (Today, label) keep them: a subtask due today is a
// task the user has to see, exactly as in Todoist itself. `withTimes` (Today) adds
// when each task starts and how long it takes.
function mapTasks(raw, counts, prefixProject, dropChildren, withTimes) {
  var out = [];
  (raw || []).forEach(function (t) {
    if (dropChildren && t.parent_id) { return; }
    var title = String(t.content || '');
    if (prefixProject) {
      var nm = selNameById(String(t.project_id));
      if (nm) title = nm + ' · ' + title;
    }
    var done = t.is_completed || t.checked || t.completed || false;
    out.push({
      id: t.id, title: title, done: !!done,
      due: formatDue(t.due, withTimes ? today.minutesOf(t) : 0),
      time: withTimes ? today.timeOf(t) : null,
      sub: counts[String(t.id)] || 0,
      sectionId: t.section_id ? String(t.section_id) : '',
      order: Number(t.child_order !== undefined ? t.child_order : t.order) || 0
    });
  });
  return out;
}

// Groups a project's tasks the way Todoist shows them: the unsectioned tasks
// first, then each section in its Todoist order, each group in Todoist's own
// order (child_order). Sections without open tasks are left out. Returns
// { tasks, sections }, where each task gets `section` = 1-based index into
// sections ([{id, name}]; 0 = none). `sections` null (the fetch failed) leaves the list as it came.
// Tasks of a section that is unknown, or beyond the watch's MAX_SECTIONS, join
// the unsectioned group rather than sit under another section's header.
function groupBySection(tasks, sections) {
  if (!sections) {
    tasks.forEach(function (t) { t.section = 0; });
    return { tasks: tasks, sections: [] };
  }
  var orderOf = function (o) {
    var v = Number(o.section_order !== undefined ? o.section_order : o.order);
    return isNaN(v) ? 0 : v;
  };
  var ordered = sections.slice().sort(function (a, b) { return orderOf(a) - orderOf(b); });

  // Number the sections that have tasks, in order, up to the watch's cap.
  var used = {};
  tasks.forEach(function (t) { if (t.sectionId) { used[t.sectionId] = true; } });
  var shown = [];
  var idxOf = {};
  ordered.forEach(function (sec) {
    var id = String(sec.id);
    if (used[id] && shown.length < MAX_SECTIONS) {
      shown.push({ id: id, name: String(sec.name || '') });
      idxOf[id] = shown.length;
    }
  });

  var rows = tasks.map(function (t, i) {
    t.section = (t.sectionId && idxOf[t.sectionId]) || 0;
    return { t: t, i: i };
  });
  rows.sort(function (a, b) {
    if (a.t.section !== b.t.section) { return a.t.section - b.t.section; }
    if (a.t.order !== b.t.order) { return a.t.order - b.t.order; }
    return a.i - b.i;
  });
  return { tasks: rows.map(function (r) { return r.t; }), sections: shown };
}

var LABEL_PREFIX = 'label:';

// Fetches the tasks carrying a given label, tolerant of either v1 filter form.
// Note: Todoist's `@name` filter matches single-token label names; a label name
// with spaces may not match (consistent with the app's pragmatic scope).
function getLabelTasks(name, cb) {
  var q = encodeURIComponent('@' + name);
  request('GET', '/tasks/filter?query=' + q + '&limit=200', null, function (ok, status, data) {
    if (ok) { cb(asList(data)); return; }
    request('GET', '/tasks?filter=' + q + '&limit=200', null, function (ok2, s2, d2) {
      cb(ok2 ? asList(d2) : null);
    });
  });
}

function isMixed(listId) {   // tasks of several projects
  return listId === TODAY_ID || listId.indexOf(LABEL_PREFIX) === 0;
}

// Gets a list from Todoist; cb(listOrNull), in the form `lists` keeps.
function fetchList(listId, cb) {
  var age = listsAge;
  function keep(id, list) {
    noteProjects(list.tasks);
    if (age === listsAge) { lists[id] = list; }
    cb(list);
  }
  if (isMixed(listId)) {
    // The subtasks are fetched as well: the list itself has only those that are due
    // today (or carry the label), and a task has to show that it has any.
    var tasks, subs, pending = 2;
    var both = function () {
      if (--pending > 0) { return; }
      if (!tasks) { cb(null); return; }
      if (!subs) { console.log('subtasks not fetched, counting the ones we know'); }
      keep(listId, { tasks: tasks, subs: subs });
    };
    var got = function (list) { tasks = list; both(); };
    if (listId === TODAY_ID) { getTodayTasks(got); }
    else { getLabelTasks(listId.slice(LABEL_PREFIX.length), got); }
    apiGetAll('/tasks/filter?query=subtask&limit=200', function (list) { subs = list; both(); });
  } else if (levels.isLevel(listId)) {
    // A whole project at once, which also says which subtasks have their own.
    var id = levels.parentOf(listId);
    var ofProject = function (projectId) {
      fetchProjectTasks(projectId, function (list) {
        if (!list) { cb(null); return; }
        var known = lists[projectId];
        keep(projectId, { tasks: list, sections: known && known.sections });
      });
    };
    if (projectOf[id]) { ofProject(projectOf[id]); return; }
    request('GET', '/tasks/' + encodeURIComponent(id), null, function (ok, status, data) {
      if (ok && data && data.project_id) { ofProject(String(data.project_id)); } else { cb(null); }
    });
  } else {
    // Tasks and sections in parallel; a failed section fetch only loses the
    // headers, never the list.
    var raw, sections, left = 2;
    var finish = function () {
      if (--left > 0) { return; }
      if (!raw) { cb(null); return; }
      if (sections) {
        sectionState.prune(listId, sections.map(function (s) { return String(s.id); }));
      }
      keep(listId, { tasks: raw, sections: sections || undefined });
    };
    fetchProjectTasks(listId, function (list) { raw = list; finish(); });
    apiGetList('/sections?project_id=' + encodeURIComponent(listId) + '&limit=200',
      function (list) { sections = list; finish(); });
  }
}

// The list as it was last fetched, if nothing changed since.
function savedList(listId) {
  if (levels.isLevel(listId)) { return lists[projectOf[levels.parentOf(listId)]]; }
  var list = lists[listId];
  return list && (isMixed(listId) || list.sections) ? list : undefined;
}

// The number of open subtasks of the tasks in a mixed list. Without the list of all
// subtasks it goes by the projects seen so far and by the list itself.
function mixedCounts(list) {
  if (list.subs) { return levels.counts(closer.without(list.subs)); }
  var m = levels.counts(closer.without(list.tasks));
  Object.keys(lists).forEach(function (id) {
    if (isMixed(id)) { return; }
    var c = levels.counts(closer.without(lists[id].tasks));
    Object.keys(c).forEach(function (t) { m[t] = Math.max(m[t] || 0, c[t]); });
  });
  return m;
}

// What the watch gets to see of a list: { tasks, sections, todayCount }.
function viewOf(listId, list) {
  var raw = closer.without(list.tasks);
  if (isMixed(listId)) {
    var isToday = listId === TODAY_ID;
    var shown = isToday ? today.arrange(raw, new Date(), MAX_TASKS) : raw;
    return { tasks: mapTasks(shown, mixedCounts(list), true, false, isToday),
             todayCount: isToday ? raw.length : undefined };
  }
  if (levels.isLevel(listId)) {
    return { tasks: mapTasks(levels.children(raw, levels.parentOf(listId)), levels.counts(raw)) };
  }
  return groupBySection(mapTasks(raw, levels.counts(raw), false, true), list.sections);
}

// Sends a list to the watch: at once as it was last fetched, when we have that, and
// again if Todoist turns out to have something else by now.
function loadTasks(listId) {
  if (!getToken()) { sendLoad(LOAD_UNCONFIGURED); return; }
  current.projectId = listId;
  var load = ++listLoad;
  var sent = null;
  function show(list) {
    var view = viewOf(listId, list);
    var text = JSON.stringify(view);
    if (text === sent) { return; }
    sent = text;
    load = ++listLoad;   // ends the sending of an earlier one
    streamTasks(load, listId, view.tasks, view.todayCount, view.sections);
  }
  var saved = savedList(listId);
  if (saved) { show(saved); } else { sendLoad(LOAD_LOADING); }
  fetchList(listId, function (list) {
    if (load !== listLoad) { return; }
    if (list) { show(list); } else if (!saved) { sendLoad(LOAD_ERROR); }
  });
}

// Fetches the user's labels and streams their names to the watch.
function loadLabels() {
  var token = getToken();
  if (!token) { sendLoad(LOAD_UNCONFIGURED); return; }
  sendLoad(LOAD_LOADING);
  apiGetList('/labels?limit=200', function (labels) {
    if (labels === null) { sendLoad(LOAD_ERROR); return; }
    streamLabels(labels.map(function (l) { return l.name; }));
  });
}

// Sends the detail head (description + labels + subtask count), then streams the
// subtasks one message at a time, advancing on each ACK.
function streamTaskDetail(load, taskId, desc, labels, subs, counts) {
  var count = Math.min(subs.length, MAX_SUBTASKS);
  var head = {};
  head[keys.TASK_DETAIL_ID] = String(taskId);
  head[keys.TASK_DETAIL_DESC] = desc;
  head[keys.TASK_DETAIL_LABELS] = labels;
  head[keys.SUB_COUNT] = count;
  Pebble.sendAppMessage(head, function () {
    var i = 0;
    function next() {
      if (i >= count || load !== detailLoad) return;
      var msg = {};
      msg[keys.SUB_INDEX] = i;
      msg[keys.SUB_ID] = String(subs[i].id);
      msg[keys.SUB_TITLE] = String(subs[i].content || '').substring(0, 95);
      var sub = counts[String(subs[i].id)];
      if (sub) { msg[keys.TASK_SUBCOUNT] = sub; }
      sendRecord(msg, 'subtask ' + i, function () { i++; next(); });
    }
    next();
  }, function () { console.log('detail head send failed'); });
}

// Fetches one task's description, labels and open subtasks on demand for the
// detail view. Always replies (empty on failure) so the watch stops waiting.
// An empty id means the watch closed the detail view.
function sendTaskDetail(taskId) {
  var load = ++detailLoad;
  if (!taskId) { current.detailId = ''; return; }
  current.detailId = String(taskId);
  request('GET', '/tasks/' + encodeURIComponent(taskId), null, function (ok, status, data) {
    var desc = '', labels = '', projectId = '';
    if (ok && data) {
      desc = String(data.description || '').substring(0, 500);
      labels = (data.labels || []).join(',').substring(0, 150);
      projectId = data.project_id ? String(data.project_id) : '';
    }
    function send(raw) {
      if (load !== detailLoad) { return; }
      raw = closer.without(raw || []);
      streamTaskDetail(load, taskId, desc, labels, levels.children(raw, taskId), levels.counts(raw));
    }
    if (projectId) { fetchProjectTasks(projectId, send); } else { send(null); }
  });
}

// Re-sends the open detail view after something changed underneath it.
function refreshDetail() {
  if (current.detailId) { sendTaskDetail(current.detailId); }
}

// Splits a leading or trailing Dutch date phrase off the spoken text so it can be
// passed as `due_string` on its own (Todoist can't parse a date out of a whole
// sentence). Todoist still interprets the phrase; we only separate it.
// e.g. "woensdag de nieuwe klassen aanpassen" -> {content:"de nieuwe klassen aanpassen", due:"woensdag"}
function splitDueDate(text) {
  var t = String(text).trim();
  var WD = 'maandag|dinsdag|woensdag|donderdag|vrijdag|zaterdag|zondag';
  var REL = 'vandaag|morgen|overmorgen|vanavond|vanmiddag|vanochtend|vannacht';
  var MOD = 'aanstaande|komende|volgende|deze';
  var core = '(?:over\\s+\\d+\\s+(?:dag(?:en)?|we(?:ek|ken)|maand(?:en)?)' +
             '|(?:' + MOD + ')\\s+we(?:ek|ken)(?:\\s+(?:' + WD + '))?' +
             '|(?:' + MOD + ')\\s+maand(?:en)?' +
             '|(?:' + MOD + ')\\s+(?:' + WD + ')' +
             '|(?:' + WD + ')' +
             '|(?:' + REL + '))';

  // Leading: optional "op ", the date phrase, then the task text.
  var lead = new RegExp('^(?:op\\s+)?(' + core + ')\\b[\\s,]*', 'i');
  var m = t.match(lead);
  if (m) {
    var rest = t.slice(m[0].length).trim();
    if (rest) { return { content: rest, due: m[1] }; }
  }
  // Trailing: the task text, then optional "op " and the date phrase.
  var trail = new RegExp('[\\s,]*(?:op\\s+)?(' + core + ')\\s*$', 'i');
  m = t.match(trail);
  if (m) {
    var head = t.slice(0, m.index).trim();
    if (head) { return { content: head, due: m[1] }; }
  }
  return { content: t, due: '' };
}

// Todoist's Dutch date parser accepts "volgende" but rejects "komende"/"aanstaande"
// and "deze <dag>" (HTTP 400). Rewrite those to a form it accepts: a bare weekday
// already means the coming one; "deze week/maand" -> "volgende week/maand".
function normalizeDue(due) {
  var d = due.toLowerCase().replace(/^op\s+/, '').trim();
  d = d.replace(/\b(komende|aanstaande|deze)\s+(maandag|dinsdag|woensdag|donderdag|vrijdag|zaterdag|zondag)\b/, '$2');
  d = d.replace(/\b(komende|aanstaande|deze)\s+(week|maand)\b/, 'volgende $2');
  return d;
}

// Splits a dictated line into the task text and the ordered due_string
// candidates to try, ending with '' (create without a date). Each failed attempt
// (400) creates nothing, so retrying can't duplicate the task.
function parseDictated(content) {
  var parts = splitDueDate(content);
  var dues = [];
  if (parts.due) {
    dues.push(parts.due);
    var norm = normalizeDue(parts.due);
    if (norm && dues.indexOf(norm) < 0) { dues.push(norm); }
  }
  dues.push('');  // last resort: plain task
  return { title: parts.content.replace(/\s*\.\s*$/, ''), dues: dues };  // drop a dictated trailing "."
}

// Creates a task from `body` plus each due candidate in turn; cb(ok) when one
// lands or all have failed.
function createWithDue(body, dues, cb) {
  function attempt(i) {
    var b = {};
    Object.keys(body).forEach(function (k) { b[k] = body[k]; });
    if (dues[i]) { b.due_string = dues[i]; b.due_lang = 'nl'; }
    apiPost('/tasks', b, function (ok) {
      if (ok) { cb(true); return; }
      if (i + 1 < dues.length) { attempt(i + 1); }
      else { cb(false); }
    });
  }
  attempt(0);
}

function addTask(projectId, content) {
  if (!content) return;
  if (!projectId || projectId === TODAY_ID) { projectId = getDefId(); }
  if (!projectId || projectId === TODAY_ID) { sendLoad(LOAD_ERROR); return; }

  var p = parseDictated(content);
  console.log('addTask: title="' + p.title + '" due="' + p.dues[0] + '"');
  createWithDue({ content: p.title, project_id: projectId }, p.dues, function (ok) {
    forgetLists();
    if (ok) { loadTasks(projectId); syncTimeline(); }
    else { sendLoad(LOAD_ERROR); }
  });
}

// Creates a subtask under `parentId`; it inherits the parent's project.
function addSubtask(parentId, content) {
  if (!parentId || !content) return;
  var p = parseDictated(content);
  console.log('addSubtask: title="' + p.title + '" due="' + p.dues[0] + '"');
  createWithDue({ content: p.title, parent_id: parentId }, p.dues, function (ok) {
    forgetLists();
    if (ok) { loadTasks(current.projectId); refreshDetail(); syncTimeline(); }
    else { sendLoad(LOAD_ERROR); }
  });
}

var closer = closes.create(function (taskId, cb) {
  apiPost('/tasks/' + encodeURIComponent(taskId) + '/close', null, cb);
}, function (allOk) {
  forgetLists();
  // Closing a subtask from the detail view leaves that view open, so refresh it
  // as well as the list behind it.
  if (allOk) { loadTasks(current.projectId); refreshDetail(); }
  else { sendLoad(LOAD_ERROR); }
  syncTimeline();
});

function closeTasks(joined, seq) {
  // What is loading now still has these tasks; a new load follows.
  if (closer.add(joined, seq)) { listLoad++; detailLoad++; }
}

function deleteTask(taskId) {
  if (!taskId) return;
  forgetLists();
  request('DELETE', '/tasks/' + encodeURIComponent(taskId), null, function (ok) {
    forgetLists();
    if (ok) { loadTasks(current.projectId); syncTimeline(); }
    else { sendLoad(LOAD_ERROR); }
  });
}

// --- Timeline pins -----------------------------------------------------------
// Pushes upcoming tasks (a short window ahead, from the selected projects only)
// to the user's Pebble timeline via Rebble's web API, keyed by task id. Proven
// to work on a sideloaded app: getTimelineToken returns a token and Rebble's
// timeline-api.rebble.io accepts pins pushed with it. Entirely phone-side; the
// watch C code is not involved. Opt-in via the TIMELINE_ENABLED setting.
var TIMELINE_API = 'https://timeline-api.rebble.io/v1/user/pins/';
var TL_WINDOW_DAYS = 3;   // pin tasks due today .. +3 days
var TL_ALLDAY_HOUR = 8;   // all-day tasks (no due time) get pinned at 08:00 local
var TL_MAX_PINS = 30;
var TL_ICON = 'system://images/TIMELINE_CALENDAR';
var TL_COLOR = '#E44332';  // Todoist red
var s_tlToken = null;      // per-session cache of the timeline token

function getTimelineEnabled() { return localStorage.getItem('TL_ENABLED') === '1'; }
// Whether tasks with a date but no time get a pin and a reminder too. Default on.
function getTimelineAllDay() { return localStorage.getItem('TL_ALLDAY') !== '0'; }
// Map of { pinId: signature } for the pins we currently have on the timeline,
// so a sync can diff and only PUT changed pins / DELETE removed ones.
function getPinMap() { try { return JSON.parse(localStorage.getItem('TL_PINS') || '{}'); } catch (e) { return {}; } }
function setPinMap(m) { localStorage.setItem('TL_PINS', JSON.stringify(m)); }

// Runs cb(token) with a timeline token (cached for the session); cb(null) on failure.
function withTimelineToken(cb) {
  if (s_tlToken) { cb(s_tlToken); return; }
  Pebble.getTimelineToken(
    function (t) { s_tlToken = t; cb(t || null); },
    function (e) { console.log('timeline token failed: ' + JSON.stringify(e)); cb(null); });
}

// PUT/DELETE a pin on the Rebble timeline; cb(ok, status).
function tlRequest(method, id, body, cb) {
  withTimelineToken(function (token) {
    if (!token) { cb(false, 0); return; }
    var xhr = new XMLHttpRequest();
    xhr.open(method, TIMELINE_API + id);
    xhr.setRequestHeader('X-User-Token', token);
    if (body) { xhr.setRequestHeader('Content-Type', 'application/json'); }
    xhr.timeout = 15000;
    xhr.onload = function () { cb(xhr.status >= 200 && xhr.status < 300, xhr.status); };
    xhr.onerror = function () { cb(false, 0); };
    xhr.ontimeout = function () { cb(false, 0); };
    xhr.send(body ? JSON.stringify(body) : null);
  });
}

// A task's pin time as a Date: its due time, or TL_ALLDAY_HOUR local for a
// whole-day task. Null if the task should not get a pin: no usable due date, or
// no time while whole-day tasks are turned off.
function taskPinTime(t, allDay) {
  var parsed = parseDue(t.due);
  if (!parsed || (!parsed.timed && !allDay)) { return null; }
  if (!parsed.timed) { parsed.when.setHours(TL_ALLDAY_HOUR, 0, 0, 0); }
  return parsed.when;
}

// Reconciles the timeline with the current upcoming tasks. When the feature is
// off, removes any pins we previously pushed. Safe to call often.
function syncTimeline() {
  var map = getPinMap();

  if (!getTimelineEnabled()) {
    var stale = Object.keys(map);
    if (!stale.length) { return; }
    stale.forEach(function (id) {
      tlRequest('DELETE', id, null, function (ok) { if (ok) { delete map[id]; setPinMap(map); } });
    });
    return;
  }

  if (!getToken()) { return; }
  var sel = getSel();
  if (!sel.length) { return; }
  var selNames = {};
  sel.forEach(function (p) { selNames[p.id] = p.name; });

  var allDay = getTimelineAllDay();
  var now = Date.now();
  var dayStart = new Date(); dayStart.setHours(0, 0, 0, 0);
  var windowStart = dayStart.getTime();
  var windowEnd = windowStart + (TL_WINDOW_DAYS + 1) * 86400000;

  // Fetch everything due up to the horizon; filter to the window + selected projects below.
  var q = encodeURIComponent('due before: +' + (TL_WINDOW_DAYS + 1) + ' days');
  request('GET', '/tasks/filter?query=' + q + '&limit=200', null, function (ok, status, data) {
    if (!ok) { console.log('timeline: task fetch failed ' + status); return; }
    var tasks = asList(data);

    var desired = {};  // pinId -> { pin, sig }
    for (var i = 0; i < tasks.length; i++) {
      if (Object.keys(desired).length >= TL_MAX_PINS) { break; }
      var t = tasks[i];
      var pid = String(t.project_id);
      if (!(pid in selNames)) { continue; }
      var when = taskPinTime(t, allDay);
      if (!when) { continue; }
      var ms = when.getTime();
      if (ms < windowStart || ms >= windowEnd) { continue; }

      var id = 'pebbledoist-task-' + t.id;
      var title = String(t.content || '(taak)').substring(0, 64);
      var iso = when.toISOString();
      var pin = {
        id: id,
        time: iso,
        layout: {
          type: 'genericPin',
          title: title,
          body: selNames[pid] || '',
          tinyIcon: TL_ICON,
          primaryColor: TL_COLOR
        }
      };
      // Only attach a reminder that still lies in the future (past reminders are
      // pointless and can get the pin rejected).
      if (ms > now) {
        pin.reminders = [
          { time: iso, layout: { type: 'genericReminder', title: title, tinyIcon: TL_ICON } }
        ];
      }
      var sig = iso + '|' + title + '|' + (ms > now ? 'r' : '');
      desired[id] = { pin: pin, sig: sig };
    }

    // Remove pins that are no longer wanted (completed / deleted / rescheduled out).
    Object.keys(map).forEach(function (id) {
      if (!(id in desired)) {
        tlRequest('DELETE', id, null, function (okd) { if (okd) { delete map[id]; setPinMap(map); } });
      }
    });
    // Push new or changed pins.
    Object.keys(desired).forEach(function (id) {
      if (map[id] === desired[id].sig) { return; }  // unchanged
      tlRequest('PUT', id, desired[id].pin, function (okp, st) {
        if (okp) { map[id] = desired[id].sig; setPinMap(map); }
        else { console.log('timeline PUT ' + id + ' -> ' + st); }
      });
    });
    console.log('timeline sync: desired=' + Object.keys(desired).length);
  });
}

// --- Lifecycle ---------------------------------------------------------------

Pebble.addEventListener('ready', function () {
  loadProjects();
  syncTimeline();
});

Pebble.addEventListener('appmessage', function (e) {
  var d = (e && e.payload) || {};
  if (d.REFRESH !== undefined) {
    loadProjects();
  } else if (d.REQUEST_TASKS !== undefined) {
    loadTasks(String(d.PROJECT_ID || ''));
  } else if (d.SECTION_ID !== undefined) {
    sectionState.setCollapsed(String(d.SECTION_ID), String(d.PROJECT_ID || ''), !!d.SECTION_COLLAPSED);
  } else if (d.REQUEST_LABELS !== undefined) {
    loadLabels();
  } else if (d.REQUEST_TASK_DETAIL !== undefined) {
    sendTaskDetail(String(d.REQUEST_TASK_DETAIL));
  } else if (d.ADD_TASK !== undefined) {
    addTask(String(d.PROJECT_ID || ''), String(d.ADD_TASK || ''));
  } else if (d.ADD_SUBTASK !== undefined) {
    addSubtask(String(d.PARENT_ID || ''), String(d.ADD_SUBTASK || ''));
  } else if (d.CLOSE_TASK !== undefined) {
    closeTasks(String(d.CLOSE_TASK), d.CLOSE_SEQ);
  } else if (d.DELETE_TASK !== undefined) {
    deleteTask(String(d.DELETE_TASK));
  }
});

// Rebuild the settings page with the live project list, then open it.
Pebble.addEventListener('showConfiguration', function () {
  // Clay prefers the values it saved itself over the ones in the config, and it
  // saves the project ticks by position: as soon as the list has another order
  // or a new project, the wrong ones are ticked. settingsSnapshot() has it all.
  localStorage.removeItem('clay-settings');
  var token = getToken();
  if (!token) {
    clay = new Clay(buildConfig(getPageLang(), null, settingsSnapshot()), null, { autoHandleEvents: false });
    Pebble.openURL(clay.generateUrl());
    return;
  }
  fetchProjects(function (order) {
    if (order) {
      console.log('showConfig: fetched ' + order.length + ' projects');
      // The page knows no task counts, so "most tasks" shows Todoist's order here.
      localStorage.setItem('ALL_PROJECTS', JSON.stringify(
        projects.sortProjects(order, getProjectSort(), order)));
    } else {
      console.log('showConfig: GET /projects failed (token invalid or no network?)');
    }
    clay = new Clay(buildConfig(getPageLang(), getAllProjects(), settingsSnapshot()), null,
      { autoHandleEvents: false });
    Pebble.openURL(clay.generateUrl());
  });
});

// Current values used to pre-fill the settings form.
function settingsSnapshot() {
  return {
    token: getToken(),
    sel: getSel(),
    langRaw: getLangRaw(),
    fontSize: getFontSize(),
    quickComplete: getQuickComplete(),
    doneSound: getDoneSound(),
    jumpNow: getJumpNow(),
    background: getBackground(),
    startView: getStartView(),
    defId: getDefId(),
    tlEnabled: getTimelineEnabled(),
    tlAllDay: getTimelineAllDay(),
    projectSort: getProjectSort(),
    sectionsCollapsed: sectionState.getDefault()
  };
}

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) { return; }
  // Read both keyings/conversions; Clay differs by version for array components.
  var sConv = clay.getSettings(e.response);          // convert=true (numeric keys)
  var sRaw = clay.getSettings(e.response, false);    // raw (messageKey-name keys)

  // Clay's raw settings wrap each value as { value: X }; convert=true mangles
  // array components (checkboxgroup) to a scalar, so prefer the raw name-keyed
  // form and unwrap it.
  function unwrap(v) {
    return (v && typeof v === 'object' && !Array.isArray(v) && ('value' in v)) ? v.value : v;
  }
  function pick(name) {
    var c = [sRaw[name], sRaw[keys[name]], sConv[keys[name]]];
    for (var j = 0; j < c.length; j++) {
      if (c[j] !== undefined && c[j] !== null) return unwrap(c[j]);
    }
    return undefined;
  }

  var token = (pick('TODOIST_TOKEN') || '').toString().trim();
  var all = getAllProjects();
  var sel = selectionFromRaw(pick('PROJECTS_SEL'), all);
  var lang = parseInt(pick('LANGUAGE'), 10);
  if (isNaN(lang)) { lang = 255; }  // 255 = Automatic (follow watch locale)
  var fontSize = parseInt(pick('FONT_SIZE'), 10);
  if (!(fontSize >= 0 && fontSize <= 3)) { fontSize = 3; }
  var quickComplete = !!pick('QUICK_COMPLETE');
  var doneSound = !!pick('DONE_SOUND');
  var jumpNow = !!pick('JUMP_NOW');
  var background = parseInt(pick('BACKGROUND'), 10) || 0;
  var startView = parseInt(pick('START_VIEW'), 10) || 0;
  var defId = (pick('DEFAULT_PROJECT') || '').toString();
  var defName = (defId === TODAY_ID) ? '' : nameForId(defId, all);
  var tlEnabled = !!pick('TIMELINE_ENABLED');

  // Token value is never logged.
  console.log('webviewclosed: tokenLen=' + token.length + ' allProjects=' + all.length +
              ' selected=' + sel.length +
              ' selRawConv=' + JSON.stringify(sConv[keys.PROJECTS_SEL]) +
              ' selRawName=' + JSON.stringify(sRaw.PROJECTS_SEL) +
              ' selKeys=' + Object.keys(sRaw).join(','));

  localStorage.setItem('TOKEN', token);
  forgetLists();   // perhaps another account
  localStorage.setItem('SEL', JSON.stringify(sel));
  localStorage.setItem('LANG', String(lang));
  localStorage.setItem('FONT_SIZE', String(fontSize));
  localStorage.setItem('QUICK_COMPLETE', quickComplete ? '1' : '0');
  localStorage.setItem('BACKGROUND', String(background));
  localStorage.setItem('DONE_SOUND', doneSound ? '1' : '0');
  localStorage.setItem('JUMP_NOW', jumpNow ? '1' : '0');
  localStorage.setItem('START_VIEW', String(startView));
  localStorage.setItem('DEF_ID', defId);
  localStorage.setItem('DEF_NAME', defName);
  localStorage.setItem('TL_ENABLED', tlEnabled ? '1' : '0');
  // Not on the page until there is a project list: then leave them as they are.
  var tlAllDay = pick('TIMELINE_ALLDAY');
  if (tlAllDay !== undefined) { localStorage.setItem('TL_ALLDAY', tlAllDay ? '1' : '0'); }
  var projectSort = parseInt(pick('PROJECT_SORT'), 10);
  if (!isNaN(projectSort)) { localStorage.setItem('PROJECT_SORT', String(projectSort)); }
  var sectionsCollapsed = pick('SECTIONS_COLLAPSED');
  if (sectionsCollapsed !== undefined) { sectionState.setDefault(!!sectionsCollapsed); }

  // Language, text size + quick-launch settings go to the watch (persisted there);
  // the token never does.
  var msg = {};
  msg[keys.LANGUAGE] = lang;
  msg[keys.FONT_SIZE] = fontSize;
  msg[keys.QUICK_COMPLETE] = quickComplete ? 1 : 0;
  msg[keys.BACKGROUND] = background;
  msg[keys.DONE_SOUND] = doneSound ? 1 : 0;
  msg[keys.JUMP_NOW] = jumpNow ? 1 : 0;
  msg[keys.START_VIEW] = startView;
  msg[keys.DEFAULT_PROJECT_ID] = defId;
  msg[keys.DEFAULT_PROJECT_NAME] = defName;
  Pebble.sendAppMessage(msg, function () { loadProjects(); }, function () { loadProjects(); });
  syncTimeline();  // apply the timeline toggle (push or clear pins)
});

function nameForId(id, all) {
  for (var i = 0; i < all.length; i++) { if (all[i].id === id) return all[i].name; }
  return '';
}

// Turns whatever Clay's checkboxgroup returns into the selected [{id,name}].
// Handles: a parallel boolean array, an array of selected ids/names/indices,
// a comma-separated string, or an object map {index/name: true}.
function selectionFromRaw(raw, all) {
  var sel = [];
  if (raw === undefined || raw === null) return sel;
  // Unwrap a Clay { value: [...] } wrapper if one slipped through.
  if (raw && typeof raw === 'object' && !Array.isArray(raw) && ('value' in raw)) {
    raw = raw.value;
  }
  if (raw === undefined || raw === null) return sel;

  var arr;
  if (typeof raw === 'string') {
    arr = raw.length ? raw.split(',').map(function (x) { return x.trim(); }) : [];
  } else if (Array.isArray(raw)) {
    arr = raw;
  } else if (typeof raw === 'object') {
    arr = [];
    Object.keys(raw).forEach(function (k) { if (raw[k]) arr.push(k); });
  } else {
    return sel;
  }

  var allBool = arr.length === all.length && arr.every(function (v) {
    return v === true || v === false || v === 0 || v === 1;
  });

  for (var i = 0; i < all.length && sel.length < MAX_PROJECTS; i++) {
    var picked;
    if (allBool) {
      picked = !!arr[i];
    } else {
      picked = arr.indexOf(all[i].id) >= 0 || arr.indexOf(all[i].name) >= 0 ||
               arr.indexOf(String(i)) >= 0 || arr.indexOf(i) >= 0;
    }
    if (picked) { sel.push(all[i]); }
  }
  return sel;
}
