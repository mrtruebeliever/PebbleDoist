#include "config.h"
#include "appearance.h"
#include "data.h"
#include "cache.h"
#include "i18n.h"

static void (*s_change_cb)(void) = NULL;

// Decode an integer tuple by its actual type and width. The real phone app
// packs integers at their smallest width (a 1 arrives as a 1-byte tuple), so
// reading value->int32 blindly picks up neighbouring dict bytes; the emulator
// always sends 4 bytes and never shows the bug. Clay may also send strings.
static int32_t tuple_int(const Tuple *t) {
  switch (t->type) {
    case TUPLE_CSTRING: return (int32_t)atoi(t->value->cstring);
    case TUPLE_INT:  if (t->length == 1) return t->value->int8;
                     if (t->length == 2) return t->value->int16;
                     return t->value->int32;
    case TUPLE_UINT: if (t->length == 1) return t->value->uint8;
                     if (t->length == 2) return t->value->uint16;
                     return (int32_t)t->value->uint32;
    default: return 0;
  }
}

static int  s_lang = LANG_EN;
static int  s_font_size = FONT_SIZE_AUTO;
static bool s_quick_complete = false;
static bool s_done_sound = false;
static bool s_jump_now = false;
static int  s_start_view = START_VIEW_OVERVIEW;
static char s_default_proj_id[PROJ_ID_LEN]   = "";
static char s_default_proj_name[PROJ_NAME_LEN] = "";

// Which task list the watch last asked for, and the record totals announced by
// the head of the current project/task streams. Used to persist a list's cache
// exactly once, when its final record has arrived (-1 = no stream in flight).
static char s_req_task_list[LIST_ID_LEN] = "";
static bool s_req_task_waiting = false;   // the outbox was busy; ask again once it is free
static int  s_proj_total = -1;
static int  s_task_total = -1;
static bool s_task_fresh = false;         // the list asked for has come in
static int  s_sub_total = -1;

// Completed tasks the phone does not have yet: their ids separated by '\n'. The
// first s_closes_sent characters are in the message under way. A message that
// fails goes out again unchanged, under the same number, so the phone can tell
// when it did get it the first time: completing a recurring task twice would
// skip an occurrence.
#define CLOSES_LEN 600       // more than MAX_TICKS ids
#define CLOSES_PER_MSG 400   // has to fit the outbox (pebbledoist.c)
static char s_closes[CLOSES_LEN] = "";
static int  s_closes_sent = 0;
static int  s_closes_seq = 0;

// Section toggles the phone does not have yet, oldest first.
typedef struct {
  char project_id[PROJ_ID_LEN];
  char section_id[SECTION_ID_LEN];
  bool collapsed;
} SectionToggle;
static SectionToggle s_toggles[MAX_SECTIONS];
static int           s_toggle_count = 0;

// Maps the watch's system locale (e.g. "en_US", "nl_NL") to a UI language.
static int detect_locale_lang(void) {
  const char *loc = i18n_get_system_locale();
  if (loc && loc[0] && loc[1]) {
    if (loc[0] == 'n' && loc[1] == 'l') return LANG_NL;
    if (loc[0] == 'f' && loc[1] == 'r') return LANG_FR;
    if (loc[0] == 'd' && loc[1] == 'e') return LANG_DE;
    if (loc[0] == 'e' && loc[1] == 's') return LANG_ES;
  }
  return LANG_EN;
}

// Turns a stored/received setting into an effective language: LANG_AUTO (or any
// out-of-range value) follows the system locale; 0..LANG_COUNT-1 are explicit.
static int resolve_lang(int stored) {
  if (stored >= 0 && stored < LANG_COUNT) return stored;
  return detect_locale_lang();
}

// Falls back to the default for anything outside the select's options.
static int resolve_font_size(int stored) {
  return (stored >= FONT_SIZE_SMALL && stored <= FONT_SIZE_AUTO) ? stored : FONT_SIZE_AUTO;
}

// AUTO maps the watch's text size (Settings → Display) onto the three row
// sizes. Medium rows are what the firmware's default size should look like:
// Large on screens 200px and taller, Medium below.
static int effective_font_size(int setting) {
  if (setting != FONT_SIZE_AUTO) return setting;
  int def = PBL_DISPLAY_HEIGHT >= 200 ? PreferredContentSizeLarge : PreferredContentSizeMedium;
  int step = (int)preferred_content_size() - def;
  return step < 0 ? FONT_SIZE_SMALL : (step > 0 ? FONT_SIZE_LARGE : FONT_SIZE_MEDIUM);
}

int         config_lang(void)                { return s_lang; }
int         config_font_size(void)           { return effective_font_size(s_font_size); }
bool        config_quick_complete(void)      { return s_quick_complete; }
bool        config_done_sound(void)          { return s_done_sound; }
bool        config_jump_now(void)            { return s_jump_now; }
int         config_start_view(void)          { return s_start_view; }
const char *config_default_project_id(void)  { return s_default_proj_id; }
const char *config_default_project_name(void){ return s_default_proj_name; }

void config_set_change_callback(void (*cb)(void)) { s_change_cb = cb; }

void config_load(void) {
  // Default (nothing stored yet) is LANG_AUTO -> follow the watch's locale.
  int stored = persist_exists(PERSIST_LANG) ? persist_read_int(PERSIST_LANG) : LANG_AUTO;
  s_lang = resolve_lang(stored);
  if (persist_exists(PERSIST_FONT_SIZE)) {
    s_font_size = resolve_font_size(persist_read_int(PERSIST_FONT_SIZE));
  }
  if (persist_exists(PERSIST_QUICK_COMPLETE)) {
    s_quick_complete = persist_read_int(PERSIST_QUICK_COMPLETE) != 0;
  }
  if (persist_exists(PERSIST_DONE_SOUND)) {
    s_done_sound = persist_read_int(PERSIST_DONE_SOUND) != 0;
  }
  s_jump_now = persist_exists(PERSIST_JUMP_NOW) && persist_read_int(PERSIST_JUMP_NOW) != 0;
  if (persist_exists(PERSIST_START_VIEW)) {
    s_start_view = persist_read_int(PERSIST_START_VIEW);
    if (s_start_view < 0 || s_start_view > START_VIEW_PROJECT) {
      s_start_view = START_VIEW_OVERVIEW;
    }
  }
  if (persist_exists(PERSIST_DEFAULT_PROJ_ID)) {
    persist_read_string(PERSIST_DEFAULT_PROJ_ID, s_default_proj_id, sizeof(s_default_proj_id));
  }
  if (persist_exists(PERSIST_DEFAULT_PROJ_NM)) {
    persist_read_string(PERSIST_DEFAULT_PROJ_NM, s_default_proj_name, sizeof(s_default_proj_name));
  }
}

// Copies one project's fields out of a per-project AppMessage.
static void apply_project(DictionaryIterator *iter) {
  Tuple *t_idx = dict_find(iter, MESSAGE_KEY_PROJ_INDEX);
  if (!t_idx) return;
  int idx = tuple_int(t_idx);
  Project *p = data_project(idx);
  if (!p) return;

  if (idx >= data_project_count()) {
    data_set_project_count(idx + 1);  // reveal rows progressively
  }

  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_PROJ_ID))) {
    strncpy(p->id, t->value->cstring, PROJ_ID_LEN - 1);
    p->id[PROJ_ID_LEN - 1] = '\0';
  }
  if ((t = dict_find(iter, MESSAGE_KEY_PROJ_NAME))) {
    strncpy(p->name, t->value->cstring, PROJ_NAME_LEN - 1);
    p->name[PROJ_NAME_LEN - 1] = '\0';
  }
  p->task_count = (t = dict_find(iter, MESSAGE_KEY_PROJ_TASKCOUNT)) ? tuple_int(t) : 0;
}

// The number of open subtasks; the phone leaves it out when there are none.
static uint8_t sub_count_of(DictionaryIterator *iter) {
  Tuple *t = dict_find(iter, MESSAGE_KEY_TASK_SUBCOUNT);
  if (!t) return 0;
  // A count from 128 up arrives in one byte as well, and may be marked as signed.
  int n = t->length == 1 ? t->value->uint8 : tuple_int(t);
  return n < 0 ? 0 : n > 255 ? 255 : (uint8_t)n;
}

// Copies one task's fields out of a per-task AppMessage.
static void apply_task(DictionaryIterator *iter) {
  Tuple *t_idx = dict_find(iter, MESSAGE_KEY_TASK_INDEX);
  if (!t_idx) return;
  int idx = tuple_int(t_idx);
  if (s_task_total < 0) return;    // left over from a list that is no longer wanted
  Task *tk = data_task_incoming(idx);
  if (!tk) return;

  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_TASK_ID))) {
    strncpy(tk->id, t->value->cstring, TASK_ID_LEN - 1);
    tk->id[TASK_ID_LEN - 1] = '\0';
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TASK_TITLE))) {
    strncpy(tk->title, t->value->cstring, TASK_TITLE_LEN - 1);
    tk->title[TASK_TITLE_LEN - 1] = '\0';
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TASK_DUE))) {
    strncpy(tk->due, t->value->cstring, TASK_DUE_LEN - 1);
    tk->due[TASK_DUE_LEN - 1] = '\0';
  }
  tk->done = (t = dict_find(iter, MESSAGE_KEY_TASK_DONE)) ? (tuple_int(t) != 0) : false;
  tk->sub_count = sub_count_of(iter);
  data_set_incoming_section(idx, (t = dict_find(iter, MESSAGE_KEY_TASK_SECTION)) ? tuple_int(t) : 0);
  if ((t = dict_find(iter, MESSAGE_KEY_TASK_START))) {
    TaskTime time = { .start = tuple_int(t), .minutes = MINUTES_WHOLE_DAY };
    if ((t = dict_find(iter, MESSAGE_KEY_TASK_MINUTES))) time.minutes = (int16_t)tuple_int(t);
    data_set_incoming_time(idx, time);
  }
}

// Copies one subtask out of a per-subtask AppMessage (detail view stream).
static void apply_subtask(DictionaryIterator *iter) {
  Tuple *t_idx = dict_find(iter, MESSAGE_KEY_SUB_INDEX);
  if (!t_idx) return;
  int idx = tuple_int(t_idx);
  if (s_sub_total < 0) return;
  Subtask *s = data_subtask_incoming(idx);
  if (!s) return;

  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_SUB_ID))) {
    strncpy(s->id, t->value->cstring, TASK_ID_LEN - 1);
    s->id[TASK_ID_LEN - 1] = '\0';
  }
  if ((t = dict_find(iter, MESSAGE_KEY_SUB_TITLE))) {
    strncpy(s->title, t->value->cstring, SUB_TITLE_LEN - 1);
    s->title[SUB_TITLE_LEN - 1] = '\0';
  }
  s->sub_count = sub_count_of(iter);
}

// Copies one label's name out of a per-label AppMessage.
static void apply_label(DictionaryIterator *iter) {
  Tuple *t_idx = dict_find(iter, MESSAGE_KEY_LABEL_INDEX);
  if (!t_idx) return;
  int idx = tuple_int(t_idx);
  Label *l = data_label(idx);
  if (!l) return;

  if (idx >= data_label_count()) {
    data_set_label_count(idx + 1);  // reveal rows progressively
  }

  Tuple *t;
  if ((t = dict_find(iter, MESSAGE_KEY_LABEL_NAME))) {
    strncpy(l->name, t->value->cstring, LABEL_NAME_LEN - 1);
    l->name[LABEL_NAME_LEN - 1] = '\0';
  }
}

// Applies an on-demand task-detail reply (description + labels) from the phone.
static void apply_task_detail(DictionaryIterator *iter) {
  Tuple *t_desc = dict_find(iter, MESSAGE_KEY_TASK_DETAIL_DESC);
  if (!t_desc) return;  // only the detail reply carries this key
  Tuple *t_id = dict_find(iter, MESSAGE_KEY_TASK_DETAIL_ID);
  Tuple *t_lbl = dict_find(iter, MESSAGE_KEY_TASK_DETAIL_LABELS);
  data_set_task_detail(t_id ? t_id->value->cstring : "",
                       t_desc->value->cstring,
                       t_lbl ? t_lbl->value->cstring : "");
}

void config_inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *t;

  if ((t = dict_find(iter, MESSAGE_KEY_LANGUAGE))) {
    int v = tuple_int(t);                 // may be LANG_AUTO
    persist_write_int(PERSIST_LANG, v);
    s_lang = resolve_lang(v);
  }

  if ((t = dict_find(iter, MESSAGE_KEY_FONT_SIZE))) {
    s_font_size = resolve_font_size(tuple_int(t));
    persist_write_int(PERSIST_FONT_SIZE, s_font_size);
  }

  if ((t = dict_find(iter, MESSAGE_KEY_BACKGROUND))) { appearance_set(tuple_int(t)); }

  if ((t = dict_find(iter, MESSAGE_KEY_QUICK_COMPLETE))) {
    s_quick_complete = tuple_int(t) != 0;
    persist_write_int(PERSIST_QUICK_COMPLETE, s_quick_complete ? 1 : 0);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_DONE_SOUND))) {
    s_done_sound = tuple_int(t) != 0;
    persist_write_int(PERSIST_DONE_SOUND, s_done_sound ? 1 : 0);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_JUMP_NOW))) {
    s_jump_now = tuple_int(t) != 0;
    persist_write_int(PERSIST_JUMP_NOW, s_jump_now ? 1 : 0);
  }

  // Persisted quick-launch settings from Clay.
  if ((t = dict_find(iter, MESSAGE_KEY_START_VIEW))) {
    s_start_view = tuple_int(t);
    if (s_start_view < 0 || s_start_view > START_VIEW_PROJECT) {
      s_start_view = START_VIEW_OVERVIEW;
    }
    persist_write_int(PERSIST_START_VIEW, s_start_view);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_DEFAULT_PROJECT_ID))) {
    strncpy(s_default_proj_id, t->value->cstring, sizeof(s_default_proj_id) - 1);
    s_default_proj_id[sizeof(s_default_proj_id) - 1] = '\0';
    persist_write_string(PERSIST_DEFAULT_PROJ_ID, s_default_proj_id);
  }
  if ((t = dict_find(iter, MESSAGE_KEY_DEFAULT_PROJECT_NAME))) {
    strncpy(s_default_proj_name, t->value->cstring, sizeof(s_default_proj_name) - 1);
    s_default_proj_name[sizeof(s_default_proj_name) - 1] = '\0';
    persist_write_string(PERSIST_DEFAULT_PROJ_NM, s_default_proj_name);
  }

  if ((t = dict_find(iter, MESSAGE_KEY_LOAD_STATE))) {
    data_set_load_state(tuple_int(t));
  }
  if ((t = dict_find(iter, MESSAGE_KEY_TODAY_COUNT))) {
    data_set_today_count(tuple_int(t));
  }

  // Head messages reset the relevant list; items arrive in following messages.
  // The announced total lets us persist the list's cache once it is complete.
  if ((t = dict_find(iter, MESSAGE_KEY_PROJ_COUNT))) {
    data_clear_projects();
    s_proj_total = tuple_int(t);
  }
  Tuple *t_list = dict_find(iter, MESSAGE_KEY_PROJECT_ID);
  if ((t = dict_find(iter, MESSAGE_KEY_TASK_COUNT)) &&
      (!t_list || strcmp(t_list->value->cstring, s_req_task_list) == 0)) {
    s_task_total = tuple_int(t);
    data_tasks_begin(s_task_total);
    Tuple *ts = dict_find(iter, MESSAGE_KEY_TASK_SECTIONS);
    Tuple *ti = dict_find(iter, MESSAGE_KEY_SECTION_IDS);
    Tuple *tc = dict_find(iter, MESSAGE_KEY_SECTION_STATES);
    data_set_sections(ts ? ts->value->cstring : "", ti ? ti->value->cstring : "",
                      tc ? tc->value->cstring : "");
    // A toggle still on its way to the phone is newer than what it just sent.
    for (int i = 0; i < s_toggle_count; i++) {
      data_set_section_collapsed(s_toggles[i].section_id, s_toggles[i].collapsed);
    }
  }
  // Label list head — reset; items follow. Labels are a transient view (not cached).
  if ((t = dict_find(iter, MESSAGE_KEY_LABEL_COUNT))) {
    data_labels_begin(tuple_int(t));
  }
  // Subtask head, sent with the task-detail reply; the subtasks follow. Never
  // cached (the detail view always fetches fresh).
  if ((t = dict_find(iter, MESSAGE_KEY_SUB_COUNT))) {
    s_sub_total = tuple_int(t);
    data_subtasks_begin(s_sub_total);
  }

  // Per-record streams (one message at a time).
  apply_project(iter);
  apply_task(iter);
  apply_label(iter);
  apply_task_detail(iter);
  apply_subtask(iter);

  // Once every announced record has arrived, snapshot the list to the cache so
  // the next visit paints instantly. Runs once per stream (total reset to -1).
  // An empty list (total 0) completes here at the head, saving an empty cache.
  if (s_proj_total >= 0 && data_project_count() >= s_proj_total) {
    cache_save_projects();
    s_proj_total = -1;
  }
  if (s_task_total >= 0 && data_tasks_complete()) {
    data_tasks_finish();
    cache_save_tasks(s_req_task_list);
    s_task_total = -1;
    s_task_fresh = true;
  }
  if (s_sub_total >= 0 && data_subtasks_complete()) {
    data_subtasks_finish();
    s_sub_total = -1;
  }

  // Nothing on screen changes while a list is being collected on the side.
  bool unseen = (dict_find(iter, MESSAGE_KEY_TASK_INDEX) && data_tasks_collecting()) ||
                (dict_find(iter, MESSAGE_KEY_SUB_INDEX) && data_subtasks_collecting());
  if (s_change_cb && !unseen) {
    s_change_cb();
  }
}

// --- Outbox helpers ----------------------------------------------------------

// Forgets a task list that is still coming in; what follows of it is ignored.
static void drop_incoming_tasks(void) {
  s_task_total = -1;
  data_tasks_drop();
}

// Sends the queued completions, or as many as fit in one message.
static void send_closes(void) {
  DictionaryIterator *out;
  if (!s_closes[0] || app_message_outbox_begin(&out) != APP_MSG_OK) return;
  if (s_closes_sent == 0) {
    s_closes_sent = strlen(s_closes);
    if (s_closes_sent > CLOSES_PER_MSG) {
      s_closes_sent = CLOSES_PER_MSG;
      while (s_closes[s_closes_sent] != '\n') s_closes_sent--;
    }
    s_closes_seq = s_closes_seq ? s_closes_seq + 1 : (int)time(NULL);
  }
  char end = s_closes[s_closes_sent];
  s_closes[s_closes_sent] = '\0';
  dict_write_cstring(out, MESSAGE_KEY_CLOSE_TASK, s_closes);
  s_closes[s_closes_sent] = end;
  dict_write_int(out, MESSAGE_KEY_CLOSE_SEQ, &s_closes_seq, sizeof(int), true);
  app_message_outbox_send();
}

// The phone has the completions of the last message.
static void closes_arrived(void) {
  char *rest = s_closes + s_closes_sent;
  if (*rest == '\n') rest++;
  memmove(s_closes, rest, strlen(rest) + 1);
  s_closes_sent = 0;
}

void config_request_tasks(const char *project_id) {
  // Remember which list this stream belongs to so its completion can be cached.
  if (project_id != s_req_task_list) {   // the same buffer when asking again
    strncpy(s_req_task_list, project_id ? project_id : "", sizeof(s_req_task_list) - 1);
    s_req_task_list[sizeof(s_req_task_list) - 1] = '\0';
  }

  drop_incoming_tasks();
  s_task_fresh = false;

  // Completions first, so the list that comes back is without those tasks.
  if (s_closes[0]) {
    s_req_task_waiting = true;
    send_closes();
    return;
  }

  DictionaryIterator *out;
  s_req_task_waiting = app_message_outbox_begin(&out) != APP_MSG_OK;
  if (s_req_task_waiting) return;
  int one = 1;
  dict_write_int(out, MESSAGE_KEY_REQUEST_TASKS, &one, sizeof(int), true);
  dict_write_cstring(out, MESSAGE_KEY_PROJECT_ID, project_id ? project_id : "");
  app_message_outbox_send();
}

bool config_list_arriving(void) { return s_task_total >= 0; }
bool config_list_fresh(void)    { return s_task_fresh; }

void config_request_labels(void) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  int one = 1;
  dict_write_int(out, MESSAGE_KEY_REQUEST_LABELS, &one, sizeof(int), true);
  app_message_outbox_send();
}

void config_request_task_detail(const char *task_id) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_cstring(out, MESSAGE_KEY_REQUEST_TASK_DETAIL, task_id ? task_id : "");
  app_message_outbox_send();
}

void config_add_task(const char *project_id, const char *content) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_cstring(out, MESSAGE_KEY_ADD_TASK, content ? content : "");
  dict_write_cstring(out, MESSAGE_KEY_PROJECT_ID, project_id ? project_id : "");
  app_message_outbox_send();
}

void config_add_subtask(const char *parent_id, const char *content) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_cstring(out, MESSAGE_KEY_ADD_SUBTASK, content ? content : "");
  dict_write_cstring(out, MESSAGE_KEY_PARENT_ID, parent_id ? parent_id : "");
  app_message_outbox_send();
}

void config_close_task(const char *task_id) {
  if (!task_id || !task_id[0]) return;
  size_t len = strlen(s_closes);
  if (len + 1 + strlen(task_id) + 1 > sizeof(s_closes)) {
    // Only after a long time without the phone. The task was never completed,
    // so say so; it is back after the reload that the error offers.
    APP_LOG(APP_LOG_LEVEL_ERROR, "close queue full");
    data_set_load_state(LOAD_ERROR);
    return;
  }
  if (len > 0) s_closes[len++] = '\n';
  strcpy(s_closes + len, task_id);
}

void config_send_closes(void) {
  // The phone sends the lists again once these are completed. What is still
  // coming in is from before, and would bring the tasks back for a moment.
  drop_incoming_tasks();
  s_sub_total = -1;
  data_subtasks_drop();
  send_closes();
}

void config_delete_task(const char *task_id) {
  drop_incoming_tasks();   // still has the task in it; the phone sends a new list
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  dict_write_cstring(out, MESSAGE_KEY_DELETE_TASK, task_id ? task_id : "");
  app_message_outbox_send();
}

// Sends the oldest waiting toggle. When the outbox is busy it stays queued: the
// message in the way calls config_outbox_sent or _failed when it is done.
static void send_toggle(void) {
  DictionaryIterator *out;
  if (s_toggle_count == 0 || app_message_outbox_begin(&out) != APP_MSG_OK) return;
  int state = s_toggles[0].collapsed ? 1 : 0;
  dict_write_cstring(out, MESSAGE_KEY_SECTION_ID, s_toggles[0].section_id);
  dict_write_cstring(out, MESSAGE_KEY_PROJECT_ID, s_toggles[0].project_id);
  dict_write_int(out, MESSAGE_KEY_SECTION_COLLAPSED, &state, sizeof(int), true);
  app_message_outbox_send();
}

static void drop_toggle(int i) {
  s_toggle_count--;
  for (; i < s_toggle_count; i++) s_toggles[i] = s_toggles[i + 1];
}

void config_save_section(const char *project_id, const char *section_id, bool collapsed) {
  if (!section_id || !section_id[0]) return;
  int i = 0;
  while (i < s_toggle_count && strcmp(s_toggles[i].section_id, section_id) != 0) i++;
  if (i == MAX_SECTIONS) { drop_toggle(0); i--; }
  SectionToggle *t = &s_toggles[i];
  if (i == s_toggle_count) {
    memset(t, 0, sizeof(*t));
    strncpy(t->project_id, project_id ? project_id : "", sizeof(t->project_id) - 1);
    strncpy(t->section_id, section_id, sizeof(t->section_id) - 1);
    s_toggle_count++;
  }
  t->collapsed = collapsed;
  send_toggle();
}

// What had to wait for the outbox, most urgent first.
static void outbox_next(void) {
  if (s_closes[0]) { send_closes(); }
  else if (s_req_task_waiting) { config_request_tasks(s_req_task_list); }
  else { send_toggle(); }
}

void config_outbox_sent(DictionaryIterator *iter, void *context) {
  if (dict_find(iter, MESSAGE_KEY_CLOSE_TASK)) { closes_arrived(); }
  Tuple *id = dict_find(iter, MESSAGE_KEY_SECTION_ID);
  Tuple *state = dict_find(iter, MESSAGE_KEY_SECTION_COLLAPSED);
  if (id && state) {
    for (int i = 0; i < s_toggle_count; i++) {
      // Toggled again in the meantime: then the newer state still has to go.
      if (strcmp(s_toggles[i].section_id, id->value->cstring) == 0 &&
          s_toggles[i].collapsed == (tuple_int(state) != 0)) {
        drop_toggle(i);
        break;
      }
    }
  }
  outbox_next();
}

bool config_outbox_failed(DictionaryIterator *iter) {
  // Completions that did not get through go along with the next thing the user
  // does (such as the retry on the error row) rather than retry in a loop.
  if (dict_find(iter, MESSAGE_KEY_CLOSE_TASK)) {
    s_req_task_waiting = false;
    return false;
  }
  bool toggle = dict_find(iter, MESSAGE_KEY_SECTION_ID) != NULL;
  // A failed toggle waits for the next message rather than retry in a loop.
  if (!toggle || s_req_task_waiting) { outbox_next(); }
  return toggle;
}

void config_request_refresh(void) {
  DictionaryIterator *out;
  if (app_message_outbox_begin(&out) != APP_MSG_OK) return;
  int one = 1;
  dict_write_int(out, MESSAGE_KEY_REFRESH, &one, sizeof(int), true);
  app_message_outbox_send();
}
