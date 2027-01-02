#include "task_list.h"
#include "sfx.h"
#include "data.h"
#include "cache.h"
#include "config.h"
#include "i18n.h"
#include "theme.h"
#include "dictation_flow.h"
#include "task_detail.h"
#include "header_bar.h"
#include "touch_nav.h"
#include "ticks.h"

static Window    *s_window = NULL;
static MenuLayer *s_menu = NULL;
static Layer     *s_header = NULL;
static Layer     *s_refresh_bar = NULL;   // thin accent line shown while refreshing
static bool       s_shown = false;

static char s_project_id[LIST_ID_LEN];
static char s_title[PROJ_NAME_LEN];
static TaskListMode s_mode;

static char s_sel_task_id[TASK_ID_LEN];   // task targeted by the open ActionMenu
static Task s_sel_task;                    // snapshot for the detail view

// Marquee state for the selected task row's title (see marquee_tick).
static AppTimer *s_marq_timer = NULL;
static int       s_marq_offset = 0;
static int       s_marq_pause  = 0;
#define MARQ_TICK_MS 60
#define MARQ_STEP    3
#define MARQ_PAUSE   14

// Number of non-task rows above the task rows (the "new task" row, where there is
// one place for a new task to go).
static int add_rows(void) {
  return s_mode == TASK_LIST_PROJECT || s_mode == TASK_LIST_SUBTASKS ? 1 : 0;
}
static bool is_add_row(int row) { return row < add_rows(); }

// --- Section headers -----------------------------------------------------------
//
// A project's tasks arrive grouped by Todoist section (unsectioned first). The
// list below the add row is a flat mix of task rows and a header row before each
// section's first task, so the row map below is what turns a menu row into a
// task. Entries >= 0 are task indexes; a header is stored as -section. Select or
// a tap on a header folds its section: the tasks get no rows then.
#define SECTION_ROW_H 32
static int16_t s_rows[MAX_TASKS + MAX_SECTIONS];
static int     s_row_count = 0;

static void rebuild_rows(void) {
  s_row_count = 0;
  int n = data_task_count();
  int prev = 0;
  for (int i = 0; i < n; i++) {
    int sec = (s_mode == TASK_LIST_PROJECT) ? data_task_section(i) : 0;
    if (sec != prev && sec > 0) { s_rows[s_row_count++] = (int16_t)-sec; }
    prev = sec;
    if (data_section_collapsed(sec)) { continue; }
    s_rows[s_row_count++] = (int16_t)i;
  }
}

// The task index of a menu row below the add row, or -1 for a header / no task.
static int task_index_of_row(int row) {
  int r = row - add_rows();
  if (r < 0 || r >= s_row_count) return -1;
  return s_rows[r] >= 0 ? s_rows[r] : -1;
}

// The section a header row heads (1-based), or 0 when the row is not a header.
static bool list_ready(void);

static int header_section_of_row(int row) {
  if (!list_ready() || data_task_count() == 0) return 0;   // map is from an older list
  int r = row - add_rows();
  if (r < 0 || r >= s_row_count) return 0;
  return s_rows[r] < 0 ? -s_rows[r] : 0;
}

static Task *task_of_row(int row) {
  int i = task_index_of_row(row);
  return i < 0 ? NULL : data_task(i);
}

// Layout of a task row for the configured text size. The title is drawn full width
// on one line (ellipsized when too long); when the task has a due date it sits on a
// small line at the bottom of the row (like the "dictate" subtitle under "+ New
// task"). Rows are a fixed height per text size (compact, like the add row); a task
// with no due date centres its title vertically instead of leaving a gap.
#define DUE_LINE_H 16
typedef struct {
  GFont   font;
  int16_t row_h;     // total row height
  int16_t text_y;    // title top when a due line is present
  int16_t text_h;    // title line height (also the marquee measure height)
} RowMetrics;

static RowMetrics row_metrics(void) {
  switch (config_font_size()) {
    case FONT_SIZE_SMALL:
      return (RowMetrics){ fonts_get_system_font(FONT_KEY_GOTHIC_18), 38, 2, 20 };
    case FONT_SIZE_LARGE:
      return (RowMetrics){ fonts_get_system_font(FONT_KEY_GOTHIC_28), 50, 3, 30 };
    default:
      return (RowMetrics){ fonts_get_system_font(FONT_KEY_GOTHIC_24), 44, 2, 26 };
  }
}

// True when the list should show its rows: loaded, or refreshing while cached
// rows are still present (stale-while-revalidate — avoids a loading flash).
static bool list_ready(void) {
  int s = data_load_state();
  return s == LOAD_OK || (s == LOAD_LOADING && data_task_count() > 0);
}

// --- Day plan (Vandaag) --------------------------------------------------------
//
// The watch follows the clock by itself, also on a list saved earlier: it knows
// when each task starts and how long it takes.

// Whether the task is planned for this moment. Without a length (Todoist only has
// those on its paid plans) nobody knows when it is over: it then counts until the
// next task starts, and for an hour at most.
#define NOW_WITHOUT_LENGTH SECONDS_PER_HOUR
static bool is_now(int i) {
  if (s_mode != TASK_LIST_TODAY) return false;
  TaskTime t = data_task_time(i);
  uint32_t now = time(NULL);
  if (!t.start || t.minutes == MINUTES_WHOLE_DAY || now < t.start) return false;
  if (t.minutes > 0) return now < t.start + t.minutes * SECONDS_PER_MINUTE;
  if (now >= t.start + NOW_WITHOUT_LENGTH) return false;
  for (int j = 0; j < data_task_count(); j++) {
    TaskTime other = data_task_time(j);
    if (other.minutes != MINUTES_WHOLE_DAY && other.start > t.start && other.start <= now) return false;
  }
  return true;
}

// The bottom line of a task row. In Vandaag a task of today goes without its
// date: "14:00-14:30", "14:00", or nothing when it is for the whole day.
static const char *due_label(int i, char *buf, size_t size) {
  Task *t = data_task(i);
  TaskTime when = data_task_time(i);
  if (s_mode != TASK_LIST_TODAY || !when.start) return t->due;
  time_t now = time(NULL), start = when.start;
  struct tm today = *localtime(&now);
  struct tm from = *localtime(&start);
  if (from.tm_yday != today.tm_yday || from.tm_year != today.tm_year) return t->due;
  buf[0] = '\0';
  if (when.minutes == MINUTES_WHOLE_DAY) return buf;
  size_t len = strftime(buf, size, "%H:%M", &from);
  if (when.minutes > 0) {
    time_t end = start + when.minutes * SECONDS_PER_MINUTE;
    strftime(buf + len, size - len, "-%H:%M", localtime(&end));
  }
  return buf;
}

// The task to open Vandaag at: the current one -- of several the one that started
// last -- or else the first to come. -1 when there is neither.
static int plan_index(void) {
  uint32_t now = time(NULL);
  int current = -1, next = -1;
  for (int i = 0; i < data_task_count(); i++) {
    TaskTime t = data_task_time(i);
    if (is_now(i)) {
      if (current < 0 || t.start > data_task_time(current).start) current = i;
    } else if (t.minutes != MINUTES_WHOLE_DAY && t.start > now) {
      if (next < 0 || t.start < data_task_time(next).start) next = i;
    }
  }
  return current >= 0 ? current : next;
}

// --- Selection ---------------------------------------------------------------
//
// The menu knows its selection as a row number, so it ends up on another task
// whenever rows come or go. What the user last selected is therefore kept by id,
// and sync_list() puts the selection back on it at the same height on screen.
// Until the user moves, nothing is kept and the list simply stays at the top.
static char s_keep_id[TASK_ID_LEN];     // a task, or a section when s_keep_header
static bool s_keep_header = false;
static int  s_keep_row = 0;
static bool s_syncing = false;          // the selection is being moved by us
// Still to open at the current task. Done on the saved list first and once more
// when the real one is in, unless the user has touched anything by then.
static bool s_jump = false;

static void remember_row(int row) {
  s_keep_row = row;
  s_keep_id[0] = '\0';
  if (!list_ready()) return;
  int sec = header_section_of_row(s_keep_row);
  Task *t = task_of_row(s_keep_row);
  s_keep_header = sec > 0;
  strncpy(s_keep_id, sec ? data_section_id(sec) : (t ? t->id : ""), sizeof(s_keep_id) - 1);
  s_keep_id[sizeof(s_keep_id) - 1] = '\0';
}

static void remember_selection(void) {
  s_jump = false;
  if (s_menu) remember_row(menu_layer_get_selected_index(s_menu).row);
}

// The menu row of the kept task or section, or -1. A task inside a folded
// section has no row.
static int kept_row(void) {
  if (!s_keep_id[0]) return -1;
  for (int r = 0; r < s_row_count; r++) {
    const char *id = "";
    if (s_rows[r] < 0) { if (s_keep_header) id = data_section_id(-s_rows[r]); }
    else if (!s_keep_header) { id = data_task(s_rows[r])->id; }
    if (strcmp(id, s_keep_id) == 0) return r + add_rows();
  }
  return -1;
}

// Top of a menu row within the list, going by the row map as it is now.
static int row_top(int row) {
  int y = row > 0 && add_rows() ? 44 : 0;
  for (int r = 0; r < row - add_rows() && r < s_row_count; r++) {
    y += s_rows[r] < 0 ? SECTION_ROW_H : row_metrics().row_h;
  }
  return y;
}

static int16_t get_cell_height(MenuLayer *ml, MenuIndex *ci, void *ctx);
static void marquee_start(void);

// Selects the current task when the list has just been opened; false if there is
// nothing (left) to jump to.
static bool jump_to_now(void) {
  if (!s_jump || !list_ready() || config_list_arriving() || data_task_count() == 0) return false;
  if (touch_nav_dragging()) { s_jump = false; return false; }
  int i = plan_index();
  if (config_list_fresh()) s_jump = false;
  if (i < 0) return false;
  int row = i + add_rows();   // no sections here, so no other rows in between
  menu_layer_set_selected_index(s_menu, MenuIndex(0, (uint16_t)row), MenuRowAlignCenter, false);
  layer_mark_dirty(menu_layer_get_layer(s_menu));
  remember_row(row);
  return true;
}

static void sync_list(void) {
  if (!s_menu) return;
#if !defined(PBL_ROUND)
  ScrollLayer *scroll = menu_layer_get_scroll_layer(s_menu);
  int old_offset = scroll_layer_get_content_offset(scroll).y;
#endif
  int old_top = row_top(s_keep_row);          // before the reload renews the row map
  int old_row = menu_layer_get_selected_index(s_menu).row;
  s_syncing = true;
  menu_layer_reload_data(s_menu);
  if (jump_to_now()) { s_syncing = false; return; }
  if (s_keep_id[0] && list_ready() && data_task_count() > 0) {
    int row = kept_row();
    if (row < 0 && !config_list_arriving()) {
      // Gone (completed elsewhere, say): whatever took its place.
      int last = add_rows() + s_row_count - 1;
      row = s_keep_row > last ? last : s_keep_row;
      if (header_section_of_row(row) && row < last) row++;
    }
    int top = row_top(row);
    if (row >= 0 && (row != old_row || row != menu_layer_get_selected_index(s_menu).row ||
                     top != old_top)) {
#if !defined(PBL_ROUND)
      int offset = old_offset + old_top - top;
#endif
      menu_layer_set_selected_index(s_menu, MenuIndex(0, (uint16_t)row),
                                    PBL_IF_ROUND_ELSE(MenuRowAlignCenter, MenuRowAlignNone), false);
#if !defined(PBL_ROUND)
      MenuIndex index = MenuIndex(0, (uint16_t)row);
      int view = layer_get_frame(menu_layer_get_layer(s_menu)).size.h;
      int bottom = top + get_cell_height(s_menu, &index, NULL);
      if (offset + bottom > view) offset = view - bottom;
      if (offset + top < 0) offset = -top;
      int lowest = view - scroll_layer_get_content_size(scroll).h;
      if (offset < lowest) offset = lowest;
      if (offset > 0) offset = 0;
      scroll_layer_set_content_offset(scroll, GPoint(0, offset), false);
#endif
      layer_mark_dirty(menu_layer_get_layer(s_menu));
    }
    if (row >= 0) remember_row(row);
  }
  s_syncing = false;
}

// --- Completing tasks --------------------------------------------------------

// Before tasks leave the list: when the selected one is among them, move on to
// the next one that stays, or else the previous.
static void select_next_staying(bool (*leaves)(const char *id)) {
  if (!s_keep_id[0] || s_keep_header || !leaves(s_keep_id)) return;
  rebuild_rows();
  int from = kept_row() - add_rows();
  s_keep_id[0] = '\0';
  if (from < 0) return;
  for (int step = 1; step >= -1; step -= 2) {
    for (int r = from; r >= 0 && r < s_row_count; r += step) {
      if (s_rows[r] < 0) continue;
      const char *id = data_task(s_rows[r])->id;
      if (leaves(id)) continue;
      strncpy(s_keep_id, id, sizeof(s_keep_id) - 1);
      s_keep_id[sizeof(s_keep_id) - 1] = '\0';
      return;
    }
  }
}

// Completes every ticked task and drops them from the list together. A task that
// has left the list in the meantime is somebody else's business, and one that turns
// out to have subtasks stays: completing it would complete those too.
static void complete_ticked(void) {
  if (!ticks_any()) return;
  select_next_staying(ticks_has);
  bool any = false;
  for (int i = 0; i < data_task_count(); ) {
    const char *id = data_task(i)->id;
    if (!ticks_has(id) || data_task(i)->sub_count) { i++; continue; }
    config_close_task(id);
    data_remove_task_by_id(id);   // optimistic: no waiting for the phone
    any = true;
  }
  ticks_clear();
  if (any) {
    config_send_closes();
    sfx_task_done();
  }
  task_list_reload();
  header_bar_refresh();
}

// --- Afvinken (close) ActionMenu ---------------------------------------------

static bool is_sel_task(const char *id) { return strcmp(id, s_sel_task_id) == 0; }

static void close_performed(ActionMenu *menu, const ActionMenuItem *item, void *context) {
  if (s_sel_task_id[0]) {
    config_close_task(s_sel_task_id);
    config_send_closes();
    sfx_task_done();
    select_next_staying(is_sel_task);
    data_remove_task_by_id(s_sel_task_id);   // optimistic — no loading flash
    task_list_reload();
    header_bar_refresh();
  }
}

static void delete_performed(ActionMenu *menu, const ActionMenuItem *item, void *context) {
  if (s_sel_task_id[0]) {
    config_delete_task(s_sel_task_id);
    select_next_staying(is_sel_task);
    data_remove_task_by_id(s_sel_task_id);   // optimistic — no loading flash
    task_list_reload();
    header_bar_refresh();
  }
}

static void detail_performed(ActionMenu *menu, const ActionMenuItem *item, void *context) {
  task_detail_push(&s_sel_task);
}

// Dictated subtask: created as a child of the task the menu was opened on. The
// phone reloads the list afterwards, so the row's subtask counter catches up.
static void add_sub_result(DictationResult result, const char *transcript) {
  if (result == DICTATION_RESULT_SUCCESS && transcript && transcript[0] && s_sel_task_id[0]) {
    config_add_subtask(s_sel_task_id, transcript);
  }
}

// Deferred: the action menu is still on the window stack while `performed` runs,
// and its teardown would take the dictation window down with it.
static void start_add_subtask(void *ctx) { dictation_flow_start(add_sub_result); }

static void add_sub_performed(ActionMenu *menu, const ActionMenuItem *item, void *context) {
  app_timer_register(50, start_add_subtask, NULL);
}

static void close_menu_did_close(ActionMenu *menu, const ActionMenuItem *performed, void *context) {
  action_menu_hierarchy_destroy((ActionMenuLevel *)context, NULL, NULL);
}

static void open_task_menu(Task *t) {
  s_jump = false;
  // The menu takes this window off the screen, which completes what is ticked.
  // Not this task: opening its menu means there is more to do with it.
  if (ticks_has(t->id)) { ticks_toggle(t->id, complete_ticked); }
  s_sel_task = *t;   // snapshot for the detail view (survives a background refresh)
  strncpy(s_sel_task_id, t->id, sizeof(s_sel_task_id) - 1);
  s_sel_task_id[sizeof(s_sel_task_id) - 1] = '\0';

  // Complete first (the most common action, so it's the default-highlighted item);
  // Delete opens a one-item confirm level so it can't fire on an accidental scroll.
  // So does Complete for a task with subtasks, as Todoist completes those with it.
  ActionMenuLevel *root = action_menu_level_create(4);
  if (t->sub_count) {
    ActionMenuLevel *all = action_menu_level_create(1);
    action_menu_level_add_action(all, i18n(STR_WITH_SUBTASKS), close_performed, NULL);
    action_menu_level_add_child(root, all, i18n(STR_COMPLETE));
  } else {
    action_menu_level_add_action(root, i18n(STR_COMPLETE), close_performed, NULL);
  }
  action_menu_level_add_action(root, i18n(STR_DETAILS), detail_performed, NULL);
  action_menu_level_add_action(root, i18n(STR_ADD_SUBTASK), add_sub_performed, NULL);
  ActionMenuLevel *confirm = action_menu_level_create(1);
  action_menu_level_add_action(confirm, i18n(STR_CONFIRM_DEL), delete_performed, NULL);
  action_menu_level_add_child(root, confirm, i18n(STR_DELETE));
  ActionMenuConfig cfg = {
    .root_level = root,
  // .background colours the rail down the left edge, .foreground only the
  // small crumb dot on it -- verified on the emulator. The sheet is always
  // black with white focused / grey unfocused text, not configurable here.
    .colors = { .background = theme_highlight_bg(), .foreground = theme_row_fg(true) },
    .align = ActionMenuAlignCenter,
    .did_close = close_menu_did_close,
    .context = root,
  };
  action_menu_open(&cfg);
}

// --- Dictation add -----------------------------------------------------------

static void add_result(DictationResult result, const char *transcript) {
  if (result == DICTATION_RESULT_SUCCESS && transcript && transcript[0]) {
    if (s_mode == TASK_LIST_SUBTASKS) {
      config_add_subtask(s_project_id + strlen(SUBTASKS_PREFIX), transcript);
    } else {
      config_add_task(s_project_id, transcript);
    }
    data_set_load_state(LOAD_LOADING);
    data_clear_tasks();
    task_list_reload();
  }
}

// --- Subtasks ----------------------------------------------------------------
//
// The subtasks of a task are a list like the others, in this same window, at any
// depth. What is above it is remembered here, and BACK returns to it.
typedef struct Level {
  struct Level *up;
  char         list_id[LIST_ID_LEN];
  char         title[PROJ_NAME_LEN];
  TaskListMode mode;
  char         keep_id[TASK_ID_LEN];   // the task whose subtasks were opened
  int          keep_row;
} Level;
static Level *s_up = NULL;

static void free_levels(void) {
  while (s_up) {
    Level *l = s_up;
    s_up = l->up;
    free(l);
  }
}

// Cuts off at a whole character.
static void copy_title(char *out, const char *in, size_t size) {
  size_t len = strlen(in);
  if (len >= size) {
    len = size - 1;
    while (len > 0 && ((uint8_t)in[len] & 0xC0) == 0x80) len--;
  }
  memcpy(out, in, len);
  out[len] = '\0';
}

// What comes after "Project · ". Not with strstr(): that alone is 750 bytes of
// code, and the 2 Duo has none to spare.
static const char *after_project(const char *title) {
  static const char SEP[] = " · ";
  for (const char *p = title; *p; p++) {
    if (strncmp(p, SEP, sizeof(SEP) - 1) == 0) return p + sizeof(SEP) - 1;
  }
  return title;
}

// Asks for the list the window is on now, and starts it empty.
static void load_level(void) {
  s_jump = false;
  s_row_count = 0;
  data_clear_tasks();
  data_set_load_state(LOAD_LOADING);
  config_request_tasks(s_project_id);
  if (!s_menu) return;
  s_syncing = true;
  menu_layer_set_selected_index(s_menu, MenuIndex(0, 0), MenuRowAlignTop, false);
  s_syncing = false;
  header_bar_set_active(s_header, s_title, HEADER_COUNT_TASKS);
  task_list_reload();
  marquee_start();
}

// Goes one level down without loading it; false when there is no memory for it.
static bool enter_level(const char *id, const char *title) {
  Level *l = malloc(sizeof(Level));
  if (!l) return false;
  strcpy(l->list_id, s_project_id);
  strcpy(l->title, s_title);
  l->mode = s_mode;
  strncpy(l->keep_id, id, sizeof(l->keep_id) - 1);
  l->keep_id[sizeof(l->keep_id) - 1] = '\0';
  l->keep_row = s_keep_row;
  l->up = s_up;
  s_up = l;

  // In Vandaag and a label list the title starts with the name of the project.
  if (s_mode == TASK_LIST_TODAY || s_mode == TASK_LIST_LABEL) {
    title = after_project(title);
  }
  copy_title(s_title, title, sizeof(s_title));
  snprintf(s_project_id, sizeof(s_project_id), SUBTASKS_PREFIX "%s", l->keep_id);
  s_mode = TASK_LIST_SUBTASKS;
  s_keep_id[0] = '\0';
  s_keep_row = 0;
  return true;
}

static void open_subtasks(const char *task_id, const char *task_title) {
  // Completing what is ticked moves the list these point into.
  char id[TASK_ID_LEN], title[TASK_TITLE_LEN];
  copy_title(id, task_id, sizeof(id));
  copy_title(title, task_title, sizeof(title));
  complete_ticked();
  if (enter_level(id, title)) load_level();
}

void task_list_open_nested(const char *parent_id, const char *parent_title,
                           const char *child_id, const char *child_title) {
  // Without the memory for both there is still the way through the list itself.
  if (!enter_level(parent_id, parent_title)) return;
  enter_level(child_id, child_title);
  load_level();
}

static void go_back(void) {
  if (!s_up) {
    window_stack_pop(true);
    return;
  }
  complete_ticked();
  Level *l = s_up;
  s_up = l->up;
  strcpy(s_project_id, l->list_id);
  strcpy(s_title, l->title);
  s_mode = l->mode;
  strcpy(s_keep_id, l->keep_id);   // sync_list() selects it again when it comes in
  s_keep_header = false;
  s_keep_row = l->keep_row;
  free(l);
  load_level();
}

static void back_click(ClickRecognizerRef recognizer, void *context) { go_back(); }

static ClickConfigProvider s_menu_clicks;
static void click_config(void *context) {
  s_menu_clicks(context);
  window_single_click_subscribe(BUTTON_ID_BACK, back_click);
}

// --- MenuLayer callbacks -----------------------------------------------------

static uint16_t get_num_rows(MenuLayer *ml, uint16_t section, void *ctx) {
  if (!list_ready()) return 1;                     // status row
  rebuild_rows();
  if (data_task_count() > 0) return add_rows() + s_row_count;
  // Empty: every mode gets an empty-state row. A project used to show only its
  // add row, which left no way to tell an empty project from one that failed to
  // load.
  return add_rows() + 1;
}

// Only task rows follow the text-size setting; the add and status rows keep the
// fixed height their two-line (title + subtitle) layout needs. A task row grows to
// two lines when its (unselected) title is too long for one line.
static int16_t get_cell_height(MenuLayer *ml, MenuIndex *ci, void *ctx) {
  if (!list_ready()) return 44;
  if (is_add_row(ci->row)) return 44;
  if (data_task_count() == 0) return 44;
  if (header_section_of_row(ci->row)) return SECTION_ROW_H;
  // Fixed height per text size, so a row doesn't change when a due date is
  // added/removed or when it is quick-completed.
  return row_metrics().row_h;
}

static void draw_add_row(GContext *ctx, const Layer *cell) {
  GRect b = theme_row_bounds(cell);
  bool hl = menu_cell_layer_is_highlighted(cell);
  // Dark text on the red highlight reads better in low light than white.
  graphics_context_set_text_color(ctx, theme_row_fg(hl));
  graphics_draw_text(ctx, i18n(STR_NEW_TASK), fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(b.origin.x + 8, 0, b.size.w - 12, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_context_set_text_color(ctx, theme_row_dim(hl));
  graphics_draw_text(ctx, i18n(STR_DICTATE), fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(b.origin.x + 8, 26, b.size.w - 12, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
}

// Draws a task that was ticked off and is waiting to be completed: a ticked checkbox, the title struck through, and an "Undo" hint on the right.
static void draw_done_row(GContext *ctx, GRect b, Task *t, bool hl, RowMetrics m) {
  GFont hint_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  const char *undo = i18n(STR_UNDO);
  GSize us = graphics_text_layout_get_content_size(
      undo, hint_font, GRect(0, 0, 90, 20), GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft);
  int uw = us.w;
  int title_w = b.size.w - 40 - uw - 6;   // leave a small gap before the hint

  int ty = (b.size.h - m.text_h) / 2;   // no due line here — centre it vertically
  GColor dim = theme_row_dim(hl);
  graphics_context_set_text_color(ctx, dim);
  graphics_draw_text(ctx, t->title, m.font, GRect(b.origin.x + 34, ty, title_w, m.text_h),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  // Strike-through, only as wide as the (clamped) title text.
  GSize tsz = graphics_text_layout_get_content_size(
      t->title, m.font, GRect(0, 0, 4000, m.text_h), GTextOverflowModeFill, GTextAlignmentLeft);
  int strike_w = tsz.w < title_w ? tsz.w : title_w;
  int sy = ty + m.text_h / 2;
  graphics_context_set_stroke_color(ctx, dim);
  graphics_draw_line(ctx, GPoint(b.origin.x + 34, sy), GPoint(b.origin.x + 34 + strike_w, sy));

  // "Undo" hint on the right.
  graphics_context_set_text_color(ctx, theme_row_accent(hl));
  graphics_draw_text(ctx, undo, hint_font, GRect(b.origin.x + b.size.w - 4 - uw, (b.size.h - 16) / 2, uw, 16),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  // Ticked checkbox.
  graphics_context_set_stroke_color(ctx, theme_row_fg(hl));
  graphics_draw_round_rect(ctx, GRect(b.origin.x + 10, b.size.h / 2 - 8, 16, 16), 3);
  graphics_draw_line(ctx, GPoint(b.origin.x + 13, b.size.h / 2), GPoint(b.origin.x + 16, b.size.h / 2 + 4));
  graphics_draw_line(ctx, GPoint(b.origin.x + 16, b.size.h / 2 + 4), GPoint(b.origin.x + 23, b.size.h / 2 - 5));
}

// Draws the open-subtask counter at the right of a row's bottom line: a small
// elbow (the "has children" mark) followed by the number. Returns the width it
// used, including the gap before it, so the due label can shrink to fit.
#define SUB_ICON_W 8
#define SUB_GAP    6

static int draw_sub_count(GContext *ctx, GRect b, Task *t, bool hl) {
  if (t->sub_count == 0) { return 0; }
  char buf[6];
  snprintf(buf, sizeof(buf), "%d", (int)t->sub_count);
  GFont f = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GSize ns = graphics_text_layout_get_content_size(
      buf, f, GRect(0, 0, 40, DUE_LINE_H), GTextOverflowModeFill, GTextAlignmentLeft);

  int total = SUB_ICON_W + 3 + ns.w;
  int x = b.origin.x + b.size.w - 4 - total;
  int y = b.size.h - DUE_LINE_H - 1;
  GColor c = theme_row_dim(hl);

  graphics_context_set_stroke_color(ctx, c);
  graphics_draw_line(ctx, GPoint(x + 1, y + 3), GPoint(x + 1, y + 10));
  graphics_draw_line(ctx, GPoint(x + 1, y + 10), GPoint(x + SUB_ICON_W, y + 10));
  graphics_context_set_text_color(ctx, c);
  graphics_draw_text(ctx, buf, f, GRect(x + SUB_ICON_W + 3, y, ns.w + 2, DUE_LINE_H),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
  return total + SUB_GAP;
}

// A task with subtasks opens rather than completes, so it ends in an arrow.
#define ARROW_W 14

static void draw_task_row(GContext *ctx, const Layer *cell, int index) {
  Task *t = data_task(index);
  GRect b = theme_row_bounds(cell);
  bool hl = menu_cell_layer_is_highlighted(cell);
  RowMetrics m = row_metrics();

  if (t->done || ticks_has(t->id)) { draw_done_row(ctx, b, t, hl, m); return; }

  // Title: full width on one line. When the row has a bottom line (a due date, a
  // subtask counter, or both) the title sits near the top; otherwise it is
  // vertically centred so the row has no gap.
  char due_buf[16];
  const char *due = due_label(index, due_buf, sizeof(due_buf));
  bool has_due = due[0];
  bool now = is_now(index);
  bool has_sub = t->sub_count > 0;
  int arrow_w = has_sub ? ARROW_W : 0;
  int ty = (has_due || has_sub) ? m.text_y : (b.size.h - m.text_h) / 2;
  graphics_context_set_text_color(ctx, theme_row_fg(hl));
  if (hl) {
    // Selected row: marquee the title on one line (no ellipsis).
    graphics_draw_text(ctx, t->title, m.font, GRect(b.origin.x + 34 - s_marq_offset, ty, 4000, m.text_h),
                       GTextOverflowModeFill, GTextAlignmentLeft, NULL);
    // Re-paint the checkbox column so scrolled text never runs under it.
    graphics_context_set_fill_color(ctx, theme_highlight_bg());
    graphics_fill_rect(ctx, GRect(0, 0, b.origin.x + 34, b.size.h), 0, GCornerNone);
    if (has_sub) {
      int x = b.origin.x + b.size.w - ARROW_W;
      graphics_fill_rect(ctx, GRect(x, 0, layer_get_bounds(cell).size.w - x, b.size.h), 0, GCornerNone);
    }
  } else {
    graphics_draw_text(ctx, t->title, m.font, GRect(b.origin.x + 34, ty, b.size.w - 40 - arrow_w, m.text_h),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  // Bottom line: the due date on the left, the open-subtask counter on the right
  // (either may be absent). Shown selected or not.
  int sub_w = arrow_w + draw_sub_count(ctx, GRect(b.origin.x, b.origin.y, b.size.w - arrow_w, b.size.h), t, hl);
  if (has_sub) { theme_draw_arrow(ctx, GPoint(b.origin.x + b.size.w - 5, b.size.h / 2), theme_row_fg(hl)); }
  if (has_due) {
    graphics_context_set_text_color(ctx, now ? theme_row_accent(hl) : theme_row_dim(hl));
    graphics_draw_text(ctx, due, fonts_get_system_font(now ? FONT_KEY_GOTHIC_14_BOLD : FONT_KEY_GOTHIC_14),
                       GRect(b.origin.x + 34, b.size.h - DUE_LINE_H - 1, b.size.w - 38 - sub_w, DUE_LINE_H),
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }

  // The current task: a bar down the left side, next to its time in bold.
  if (now) {
    graphics_context_set_fill_color(ctx, theme_row_accent(hl));
    graphics_fill_rect(ctx, GRect(b.origin.x + 2, 4, 4, b.size.h - 8), 0, GCornerNone);
  }

  // Empty checkbox, drawn last so it stays visible on the scrolling row.
  graphics_context_set_stroke_color(ctx, theme_row_fg(hl));
  graphics_draw_round_rect(ctx, GRect(b.origin.x + 10, b.size.h / 2 - 8, 16, 16), 3);
}

// A section header: a triangle in the checkbox column (down = open, right =
// folded) and the name in small bold accent text over a hairline, like the
// section titles in Todoist. A folded one shows how many tasks it holds.
static void draw_section_row(GContext *ctx, const Layer *cell, int section) {
  GRect b = theme_row_bounds(cell);
  bool hl = menu_cell_layer_is_highlighted(cell);
  bool collapsed = data_section_collapsed(section);
  GFont font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GColor c = theme_row_accent(hl);

  graphics_context_set_stroke_color(ctx, c);
  int cx = b.origin.x + 18, cy = b.size.h / 2;
  for (int i = 0; i < 6; i++) {
    if (collapsed) { graphics_draw_line(ctx, GPoint(cx - 3 + i, cy - 5 + i), GPoint(cx - 3 + i, cy + 5 - i)); }
    else           { graphics_draw_line(ctx, GPoint(cx - 5 + i, cy - 2 + i), GPoint(cx + 5 - i, cy - 2 + i)); }
  }

  int count_w = 0;
  graphics_context_set_text_color(ctx, c);
  if (collapsed) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%d", data_section_task_count(section));
    count_w = graphics_text_layout_get_content_size(
        buf, font, GRect(0, 0, 40, 22), GTextOverflowModeFill, GTextAlignmentLeft).w + 8;
    graphics_draw_text(ctx, buf, font, GRect(b.origin.x + b.size.w - 6 - count_w, 4, count_w, 22),
                       GTextOverflowModeFill, GTextAlignmentRight, NULL);
  }
  graphics_draw_text(ctx, data_section_name(section), font,
                     GRect(b.origin.x + 34, 4, b.size.w - 40 - count_w, 22),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  if (hl) { return; }
  graphics_context_set_stroke_color(ctx, PBL_IF_COLOR_ELSE(color_line(), color_fg()));
  graphics_draw_line(ctx, GPoint(b.origin.x + 10, b.size.h - 2),
                     GPoint(b.origin.x + b.size.w - 6, b.size.h - 2));
}

static void draw_status_row(GContext *ctx, const Layer *cell) {
  GRect b = theme_row_bounds(cell);
  bool hl = menu_cell_layer_is_highlighted(cell);
  const char *title, *sub;
  if (data_load_state() != LOAD_OK) {
    switch (data_load_state()) {
      case LOAD_LOADING: title = i18n(STR_LOADING_T); sub = i18n(STR_LOADING_S); break;
      case LOAD_ERROR:   title = i18n(STR_ERROR_T);   sub = i18n(STR_ERROR_S);   break;
      default:           title = i18n(STR_UNCONF_T);  sub = i18n(STR_UNCONF_S);  break;
    }
  } else {
    title = (s_mode == TASK_LIST_TODAY) ? i18n(STR_NOTHING_TODAY) : i18n(STR_NO_TASKS);
    sub = "";
  }
  graphics_context_set_text_color(ctx, theme_row_fg(hl));
  graphics_draw_text(ctx, title, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                     GRect(b.origin.x + 8, 2, b.size.w - 12, 28),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  graphics_context_set_text_color(ctx, theme_row_dim(hl));
  graphics_draw_text(ctx, sub, fonts_get_system_font(FONT_KEY_GOTHIC_14),
                     GRect(b.origin.x + 8, 26, b.size.w - 12, 16),
                     GTextOverflowModeFill, GTextAlignmentLeft, NULL);
}

static void draw_row(GContext *ctx, const Layer *cell, MenuIndex *ci, void *c) {
  if (!list_ready()) { draw_status_row(ctx, cell); return; }
  if (is_add_row(ci->row)) { draw_add_row(ctx, cell); return; }
  if (data_task_count() == 0) { draw_status_row(ctx, cell); return; }
  int sec = header_section_of_row(ci->row);
  if (sec) { draw_section_row(ctx, cell, sec); return; }
  int i = task_index_of_row(ci->row);
  if (data_task(i)) draw_task_row(ctx, cell, i);
}

static void select_click(MenuLayer *ml, MenuIndex *ci, void *ctx) {
  touch_tap_note_action();
  // The list is coming in row by row (see data_tasks_begin) and the selected task
  // is not back yet: the menu is on another one for the moment.
  if (s_keep_id[0] && list_ready() && config_list_arriving() && kept_row() < 0) return;
  remember_selection();
  ticks_restart();
  if (!list_ready()) {
    // Retry from the loading row too: if the phone swallowed the first
    // request, pressing the only row on screen should re-issue it.
    if (data_load_state() == LOAD_ERROR || data_load_state() == LOAD_LOADING) {
      data_set_load_state(LOAD_LOADING);
      config_request_tasks(s_project_id);
      task_list_reload();
    }
    return;
  }
  if (is_add_row(ci->row)) {
    dictation_flow_start(add_result);
    return;
  }
  if (data_task_count() == 0) return;
  int sec = header_section_of_row(ci->row);
  if (sec) {
    bool collapsed = !data_section_collapsed(sec);
    data_set_section_collapsed(data_section_id(sec), collapsed);
    config_save_section(s_project_id, data_section_id(sec), collapsed);
    menu_layer_reload_data(s_menu);   // the header keeps its row, so the selection stays on it
    return;
  }
  Task *t = task_of_row(ci->row);
  if (!t || !t->id[0]) return;
  if (t->sub_count) {                       // never ticked off by a slip of the finger
    open_subtasks(t->id, t->title);
  } else if (config_quick_complete()) {     // Select ticks it off, or undoes that
    ticks_toggle(t->id, complete_ticked);
    layer_mark_dirty(menu_layer_get_layer(s_menu));
  } else {
    open_task_menu(t);                      // Select opens the menu
  }
}

// Long-press always opens the menu (Complete / Details / Delete), so those actions
// stay reachable whether or not quick-complete is on, and for a task with subtasks.
static void select_long_click(MenuLayer *ml, MenuIndex *ci, void *ctx) {
  if (!list_ready()) return;
  remember_selection();
  if (is_add_row(ci->row) || data_task_count() == 0) return;
  Task *t = task_of_row(ci->row);
  if (t && t->id[0]) open_task_menu(t);
}

// --- Marquee (selected task row) ---------------------------------------------

static void marquee_tick(void *ctx) {
  s_marq_timer = NULL;
  if (!s_shown || !s_menu) { return; }

  int prev = s_marq_offset;
  bool scrolled = false;
  if (list_ready() && data_task_count() > 0) {
    MenuIndex mi = menu_layer_get_selected_index(s_menu);
    int trow = task_index_of_row(mi.row);
    if (trow >= 0 && trow < data_task_count()) {
      Task *t = data_task(trow);
      if (t && t->id[0]) {
        RowMetrics m = row_metrics();
        GRect fr = layer_get_frame(menu_layer_get_layer(s_menu));
        int avail = fr.size.w - 2 * THEME_FOCUSED_ROW_INSET - 40 - (t->sub_count ? ARROW_W : 0);
        GSize ts = graphics_text_layout_get_content_size(
            t->title, m.font,
            GRect(0, 0, 4000, m.text_h), GTextOverflowModeFill, GTextAlignmentLeft);
        int maxoff = ts.w - avail;
        if (maxoff > 0) {
          scrolled = true;
          if (s_marq_pause > 0) {
            s_marq_pause--;
            if (s_marq_pause == 0 && s_marq_offset >= maxoff) {
              s_marq_offset = 0; s_marq_pause = MARQ_PAUSE;   // pause again at the start
            }
          } else {
            s_marq_offset += MARQ_STEP;
            if (s_marq_offset >= maxoff) { s_marq_offset = maxoff; s_marq_pause = MARQ_PAUSE; }
          }
        }
      }
    }
  }
  if (!scrolled) { s_marq_offset = 0; }
  if (s_marq_offset != prev) { layer_mark_dirty(menu_layer_get_layer(s_menu)); }
  s_marq_timer = app_timer_register(MARQ_TICK_MS, marquee_tick, NULL);
}

static void marquee_start(void) {
  s_marq_offset = 0;
  s_marq_pause = MARQ_PAUSE;   // brief pause before the first scroll
  if (!s_marq_timer) { s_marq_timer = app_timer_register(MARQ_TICK_MS, marquee_tick, NULL); }
}

static void marquee_stop(void) {
  if (s_marq_timer) { app_timer_cancel(s_marq_timer); s_marq_timer = NULL; }
  s_marq_offset = 0;
  s_marq_pause = 0;
}

static void selection_changed(MenuLayer *ml, MenuIndex now, MenuIndex old, void *ctx) {
  s_marq_offset = 0;
  s_marq_pause = MARQ_PAUSE;
  if (s_syncing) { return; }
  s_jump = false;
  remember_row(now.row);
  ticks_restart();
}

// --- Refresh indicator -------------------------------------------------------

static void refresh_bar_update(Layer *layer, GContext *ctx) {
  graphics_context_set_fill_color(ctx, theme_accent());
  graphics_fill_rect(ctx, layer_get_bounds(layer), 0, GCornerNone);
}

// Shows the thin accent line only while a background refresh runs over cached rows.
static void update_refresh_bar(void) {
  if (!s_refresh_bar) { return; }
  bool refreshing = (data_load_state() == LOAD_LOADING && data_task_count() > 0);
  layer_set_hidden(s_refresh_bar, !refreshing);
}

// --- Touch -------------------------------------------------------------------
//
// Raw touch handled by hand; the system bridge crashes the app on firmware
// 4.33.1 (see project_list.c and touch_nav.h).

// Keeps the selection on a visible row after a drag or glide — see the longer
// explanation in project_list.c.
static void touch_settled(void) {
  if (!s_menu) { return; }
  ticks_restart();
  GRect frame = layer_get_frame(menu_layer_get_layer(s_menu));
  int row = touch_nav_row_at(s_menu, GPoint(frame.size.w / 2, frame.origin.y + frame.size.h / 2),
                             get_num_rows(s_menu, 0, NULL), get_cell_height);
  if (row >= 0) {
    menu_layer_set_selected_index(s_menu, MenuIndex(0, (uint16_t)row), MenuRowAlignNone, false);
    // MenuRowAlignNone does not scroll, and without a scroll the menu never
    // repaints — the highlight would stay invisible until the next button press.
    layer_mark_dirty(menu_layer_get_layer(s_menu));
    remember_selection();
  }
}

bool task_list_is_top(void) {
  return s_window && window_stack_get_top_window() == s_window;
}

void task_list_handle_touch(const TouchEvent *event) {
  if (!s_menu) { return; }
  GPoint point;
  switch (touch_nav_feed(menu_layer_get_scroll_layer(s_menu), event, &point)) {
    case TOUCH_NAV_TAP: {
      int row = touch_nav_row_at(s_menu, point, get_num_rows(s_menu, 0, NULL), get_cell_height);
      if (row < 0) { return; }
      MenuIndex index = MenuIndex(0, (uint16_t)row);
      menu_layer_set_selected_index(s_menu, index, MenuRowAlignNone, false);
      select_click(s_menu, &index, NULL);
      break;
    }
    // Swipe left over a task: its menu (Complete / Details / Add subtask /
    // Delete). Without this the menu is button-only, and with quick-complete on
    // a tap ticks the task off — leaving no way to reach Details by touch.
    case TOUCH_NAV_ACTIONS: {
      if (!list_ready() || data_task_count() == 0) { return; }
      int row = touch_nav_row_at(s_menu, point, get_num_rows(s_menu, 0, NULL), get_cell_height);
      if (row < 0) { return; }
      Task *t = task_of_row(row);
      if (!t || !t->id[0]) { return; }
      menu_layer_set_selected_index(s_menu, MenuIndex(0, (uint16_t)row), MenuRowAlignNone, false);
      layer_mark_dirty(menu_layer_get_layer(s_menu));
      open_task_menu(t);
      break;
    }
    case TOUCH_NAV_BACK:
      go_back();
      break;
    default:
      break;
  }
}

// --- Window ------------------------------------------------------------------

#if TOUCH_NAV_SYSTEM_BRIDGE
// The system only moves the selection on the first tap and opens the row on a
// second one; act on the row the finger actually hit, straight away.
static void tap_at(GPoint point) {
  if (!s_menu || touch_tap_action_just_ran()) { return; }
  int row = touch_nav_row_at(s_menu, point, get_num_rows(s_menu, 0, NULL), get_cell_height);
  if (row < 0) { return; }
  MenuIndex index = MenuIndex(0, (uint16_t)row);
  menu_layer_set_selected_index(s_menu, index, MenuRowAlignNone, false);
  select_click(s_menu, &index, NULL);
}
#endif

// The colours of the background setting; again whenever it may have changed.
static void apply_colors(void) {
  if (s_window) window_set_background_color(s_window, color_bg());
  if (!s_menu) return;
  menu_layer_set_normal_colors(s_menu, color_bg(), color_fg());
  menu_layer_set_highlight_colors(s_menu, theme_highlight_bg(), theme_row_fg(true));
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect b = layer_get_bounds(root);

  int top = HEADER_BAR_HEIGHT;
  s_menu = menu_layer_create(GRect(0, top, b.size.w, b.size.h - top));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = get_num_rows,
    .get_cell_height = get_cell_height,
    .draw_row = draw_row,
    .select_click = select_click,
    .select_long_click = select_long_click,
    .selection_changed = selection_changed,
  });
  apply_colors();
  menu_layer_set_click_config_onto_window(s_menu, window);
  // BACK goes up a level first; the other buttons stay the menu's.
  s_menu_clicks = window_get_click_config_provider(window);
  window_set_click_config_provider_with_context(window, click_config,
                                                window_get_click_config_context(window));
  layer_add_child(root, menu_layer_get_layer(s_menu));

  // Thin accent line just under the header bar (over the white list), while refreshing.
  s_refresh_bar = layer_create(GRect(0, top, b.size.w, 3));
  layer_set_update_proc(s_refresh_bar, refresh_bar_update);
  layer_set_hidden(s_refresh_bar, true);
  layer_add_child(root, s_refresh_bar);

  s_header = header_bar_create(b.size.w);
  layer_add_child(root, s_header);

#if TOUCH_NAV_SYSTEM_BRIDGE
  touch_tap_attach(window, tap_at);
  touch_settle_attach(window, touch_settled);
#else
  window_set_touch_bridge_disabled(window, true);
#endif

  // Paint the Vandaag list instantly from cache (other lists still fetch cold);
  // the background fetch overwrites it when it lands. Only now, so that the list
  // comes after the window in memory: making way for a longer one then leaves a
  // single piece free, which a Pebble 2 Duo needs for a full list.
  if (cache_load_tasks(s_project_id)) data_set_load_state(LOAD_OK);
}

static void window_unload(Window *window) {
  touch_gestures_release(window);
  touch_nav_reset();
  marquee_stop();
  menu_layer_destroy(s_menu);
  s_menu = NULL;
  if (s_refresh_bar) { layer_destroy(s_refresh_bar); s_refresh_bar = NULL; }
  if (s_header) { layer_destroy(s_header); s_header = NULL; }
  window_destroy(s_window);
  s_window = NULL;
  s_shown = false;
  free_levels();
}

static void window_appear(Window *window) {
  apply_colors();
  s_shown = true;
  header_bar_set_active(s_header, s_title, HEADER_COUNT_TASKS);   // project / Today / label name
  task_list_reload();   // the list may have changed underneath a menu or the detail view
  marquee_start();
  touch_nav_set_settled_handler(touch_settled);
}
static void window_disappear(Window *window) {
  s_shown = false;
  touch_nav_reset();
  marquee_stop();
  complete_ticked();   // no more waiting once the user leaves
}

void task_list_push(const char *list_id, const char *title, TaskListMode mode) {
  strncpy(s_project_id, list_id ? list_id : "", sizeof(s_project_id) - 1);
  s_project_id[sizeof(s_project_id) - 1] = '\0';
  strncpy(s_title, title ? title : "", sizeof(s_title) - 1);
  s_title[sizeof(s_title) - 1] = '\0';
  s_mode = mode;
  free_levels();
  s_keep_id[0] = '\0';
  s_keep_row = 0;
  s_row_count = 0;
  s_jump = mode == TASK_LIST_TODAY && config_jump_now();

  data_clear_tasks();
  data_set_load_state(LOAD_LOADING);
  config_request_tasks(s_project_id);

  s_window = window_create();
  window_set_background_color(s_window, color_bg());
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload,
    .appear = window_appear,
    .disappear = window_disappear,
  });
  window_stack_push(s_window, true);
}

void task_list_reload(void) {
  apply_colors();
  sync_list();
  update_refresh_bar();
}

bool task_list_is_shown(void) { return s_shown; }

void task_list_minute(void) {
  if (s_shown && s_menu && s_mode == TASK_LIST_TODAY) {
    layer_mark_dirty(menu_layer_get_layer(s_menu));
  }
}

void task_list_destroy(void) {
  if (s_window) {
    window_destroy(s_window);
    s_window = NULL;
  }
}
