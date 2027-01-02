#include "data.h"

static Project s_projects[MAX_PROJECTS];
static int     s_project_count = 0;

typedef struct {
  char name[SECTION_NAME_LEN];
  char id[SECTION_ID_LEN];
  bool collapsed;
} Section;

// The task list and the subtasks live on the heap, each no bigger than it is:
// room for the largest list would be 12 KB, out of the 64 a Pebble 2 Duo has. It
// also leaves room to collect a refreshed list next to the one on screen.
typedef struct {
  Section *sections;  // NULL without any
  int     section_count;
  int     room;      // records there is room for
  int     count;
  struct { Task task; uint8_t section; TaskTime time; } rows[];
} TaskList;
static TaskList *s_tasks = NULL;       // the list shown (NULL = no tasks)
static TaskList *s_tasks_next = NULL;  // the one being collected on the side

static void free_tasks(TaskList *l) {
  if (l) free(l->sections);
  free(l);
}

static Label  *s_labels = NULL;   // on the heap while the label list is open
static int     s_label_room = 0;
static int     s_label_count = 0;

typedef struct {
  int     room;
  int     count;
  Subtask rows[];
} SubtaskList;
static SubtaskList *s_subs = NULL;
static SubtaskList *s_subs_next = NULL;

static char s_detail_id[TASK_ID_LEN]         = "";
static char s_detail_desc[DETAIL_DESC_LEN]   = "";
static char s_detail_labels[DETAIL_LABELS_LEN] = "";
static bool s_detail_ready = false;

static int     s_load_state = LOAD_LOADING;
static int     s_today_count = -1;

int  data_today_count(void) { return s_today_count; }
void data_set_today_count(int n) { s_today_count = n; }

// --- Load state --------------------------------------------------------------

// Loading watchdog. A request the phone accepts but never answers used to leave
// the list on its spinner indefinitely, with exiting the app as the only way
// out. After this long without a reply, fall to the error state -- which does
// have a retry on it.
#define LOAD_TIMEOUT_MS 15000
static AppTimer *s_load_timer;
static void (*s_stall_cb)(void) = NULL;

void data_set_stall_callback(void (*cb)(void)) { s_stall_cb = cb; }

static void load_stalled(void *ctx) {
  s_load_timer = NULL;
  if (s_load_state != LOAD_LOADING) return;
  s_load_state = LOAD_ERROR;
  if (s_stall_cb) s_stall_cb();
}

int  data_load_state(void)      { return s_load_state; }

void data_set_load_state(int s) {
  s_load_state = s;
  if (s_load_timer) {
    app_timer_cancel(s_load_timer);
    s_load_timer = NULL;
  }
  if (s == LOAD_LOADING) {
    s_load_timer = app_timer_register(LOAD_TIMEOUT_MS, load_stalled, NULL);
  }
}

// --- Projects ----------------------------------------------------------------

int data_project_count(void) { return s_project_count; }

void data_set_project_count(int n) {
  if (n < 0) n = 0;
  if (n > MAX_PROJECTS) n = MAX_PROJECTS;
  s_project_count = n;
}

void data_clear_projects(void) {
  s_project_count = 0;
  memset(s_projects, 0, sizeof(s_projects));
}

Project *data_project(int i) {
  if (i < 0 || i >= MAX_PROJECTS) return NULL;
  return &s_projects[i];
}

// --- Tasks -------------------------------------------------------------------

int data_task_count(void) { return s_tasks ? s_tasks->count : 0; }

void data_clear_tasks(void) {
  data_tasks_drop();
  free_tasks(s_tasks);
  s_tasks = NULL;
}

Task *data_task(int i) {
  if (i < 0 || i >= data_task_count()) return NULL;
  return &s_tasks->rows[i].task;
}

TaskTime data_task_time(int i) {
  return data_task(i) ? s_tasks->rows[i].time : (TaskTime){ 0, 0 };
}

bool data_remove_task_by_id(const char *id) {
  if (!id || !id[0]) return false;
  for (int i = 0; i < data_task_count(); i++) {
    if (strcmp(s_tasks->rows[i].task.id, id) == 0) {
      s_tasks->count--;
      memmove(&s_tasks->rows[i], &s_tasks->rows[i + 1],
              (s_tasks->count - i) * sizeof(s_tasks->rows[0]));
      return true;
    }
  }
  return false;
}

// --- A list coming in --------------------------------------------------------

// Zeroed memory for `rows` records behind a head, or for fewer when there is not
// enough. Keeps some of the heap free for menus and windows. NULL if not even
// one fits; *rows is what it became.
#define HEAP_RESERVE 3000
static void *alloc_rows(size_t head, size_t row, int *rows, bool all_or_nothing) {
  for (int n = *rows; n > 0; n--) {
    size_t size = head + n * row;
    if (size + HEAP_RESERVE <= heap_bytes_free()) {
      void *p = malloc(size);
      if (p) {
        memset(p, 0, size);
        *rows = n;
        return p;
      }
    }
    if (all_or_nothing) break;
  }
  APP_LOG(APP_LOG_LEVEL_WARNING, "no room for %d rows (%d bytes free)", *rows,
          (int)heap_bytes_free());
  return NULL;
}

static TaskList *new_tasks(int rows, bool all_or_nothing) {
  TaskList *l = alloc_rows(sizeof(TaskList), sizeof(l->rows[0]), &rows, all_or_nothing);
  if (l) l->room = rows;
  return l;
}

void data_tasks_begin(int total) {
  data_tasks_drop();
  if (total > MAX_TASKS) total = MAX_TASKS;
  if (data_task_count() > 0 && total > 0) {
    s_tasks_next = new_tasks(total, true);
    if (s_tasks_next) return;
  }
  data_clear_tasks();
  if (total > 0) s_tasks = new_tasks(total, false);
}

static TaskList *incoming_tasks(void) { return s_tasks_next ? s_tasks_next : s_tasks; }

Task *data_task_incoming(int i) {
  TaskList *l = incoming_tasks();
  if (!l || i < 0 || i >= l->room) return NULL;
  if (i >= l->count) l->count = i + 1;   // on the list shown: reveals the row
  return &l->rows[i].task;
}

void data_set_incoming_section(int i, int section) {
  TaskList *l = incoming_tasks();
  if (!l || i < 0 || i >= l->room) return;
  if (section < 0 || section > MAX_SECTIONS) section = 0;
  l->rows[i].section = (uint8_t)section;
}

void data_set_incoming_time(int i, TaskTime time) {
  TaskList *l = incoming_tasks();
  if (l && i >= 0 && i < l->room) l->rows[i].time = time;
}

bool data_tasks_collecting(void) { return s_tasks_next != NULL; }

bool data_tasks_complete(void) {
  TaskList *l = incoming_tasks();
  return !l || l->count >= l->room;
}

void data_tasks_finish(void) {
  if (!s_tasks_next) return;
  free_tasks(s_tasks);
  s_tasks = s_tasks_next;
  s_tasks_next = NULL;
}

void data_tasks_drop(void) {
  free_tasks(s_tasks_next);
  s_tasks_next = NULL;
}

// --- Sections ----------------------------------------------------------------

int data_section_count(void) { return s_tasks ? s_tasks->section_count : 0; }

// Copies line `n` of '\n'-separated text; false when there is no such line.
static bool copy_line(const char *joined, int n, char *out, size_t size) {
  const char *p = joined;
  if (!p || !p[0]) return false;
  while (n-- > 0) {
    p = strchr(p, '\n');
    if (!p) return false;
    p++;
  }
  const char *end = strchr(p, '\n');
  size_t len = end ? (size_t)(end - p) : strlen(p);
  if (len > size - 1) len = size - 1;
  memcpy(out, p, len);
  out[len] = '\0';
  return true;
}

void data_set_sections(const char *names, const char *ids, const char *states) {
  TaskList *l = incoming_tasks();
  if (!l) return;
  size_t n = states ? strlen(states) : 0;
  int count = names && names[0] ? 1 : 0;
  for (const char *p = names; count && count < MAX_SECTIONS && (p = strchr(p, '\n')); p++) count++;
  free(l->sections);
  l->sections = count ? calloc(count, sizeof(Section)) : NULL;
  if (!l->sections) count = 0;
  int i = 0;
  for (; i < count && copy_line(names, i, l->sections[i].name, SECTION_NAME_LEN); i++) {
    copy_line(ids, i, l->sections[i].id, SECTION_ID_LEN);
    l->sections[i].collapsed = (size_t)i < n && states[i] == '1';
  }
  l->section_count = i;
}

// 1-based; NULL if out of range.
static Section *section_at(int section) {
  if (section < 1 || section > data_section_count()) return NULL;
  return &s_tasks->sections[section - 1];
}

const char *data_section_name(int section) {
  Section *s = section_at(section);
  return s ? s->name : "";
}

const char *data_section_id(int section) {
  Section *s = section_at(section);
  return s ? s->id : "";
}

bool data_section_collapsed(int section) {
  Section *s = section_at(section);
  return s && s->collapsed;
}

static void collapse_in(TaskList *l, const char *id, bool collapsed) {
  for (int i = 0; l && i < l->section_count; i++) {
    if (strcmp(l->sections[i].id, id) == 0) l->sections[i].collapsed = collapsed;
  }
}

void data_set_section_collapsed(const char *section_id, bool collapsed) {
  if (!section_id || !section_id[0]) return;
  collapse_in(s_tasks, section_id, collapsed);
  collapse_in(s_tasks_next, section_id, collapsed);
}

int data_section_task_count(int section) {
  int n = 0;
  for (int i = 0; i < data_task_count(); i++) {
    if (s_tasks->rows[i].section == section) n++;
  }
  return n;
}

int data_task_section(int i) {
  return data_task(i) ? s_tasks->rows[i].section : 0;
}

// --- Labels ------------------------------------------------------------------

int data_label_count(void) { return s_label_count; }

void data_set_label_count(int n) {
  if (n < 0) n = 0;
  if (n > s_label_room) n = s_label_room;
  s_label_count = n;
}

void data_labels_begin(int total) {
  data_clear_labels();
  if (total > MAX_LABELS) total = MAX_LABELS;
  if (total <= 0) return;
  s_labels = alloc_rows(0, sizeof(Label), &total, false);
  if (s_labels) s_label_room = total;
}

void data_clear_labels(void) {
  s_label_count = 0;
  s_label_room = 0;
  free(s_labels);
  s_labels = NULL;
}

Label *data_label(int i) {
  if (i < 0 || i >= s_label_room) return NULL;
  return &s_labels[i];
}

// --- On-demand task detail ---------------------------------------------------

void data_set_task_detail(const char *id, const char *desc, const char *labels) {
  strncpy(s_detail_id, id ? id : "", sizeof(s_detail_id) - 1);
  s_detail_id[sizeof(s_detail_id) - 1] = '\0';
  strncpy(s_detail_desc, desc ? desc : "", sizeof(s_detail_desc) - 1);
  s_detail_desc[sizeof(s_detail_desc) - 1] = '\0';
  strncpy(s_detail_labels, labels ? labels : "", sizeof(s_detail_labels) - 1);
  s_detail_labels[sizeof(s_detail_labels) - 1] = '\0';
  s_detail_ready = true;
}

void data_clear_task_detail(void) {
  s_detail_ready = false;
  s_detail_id[0] = '\0';
  s_detail_desc[0] = '\0';
  s_detail_labels[0] = '\0';
  data_clear_subtasks();
}

bool        data_detail_ready(void)  { return s_detail_ready; }
const char *data_detail_id(void)     { return s_detail_id; }
const char *data_detail_desc(void)   { return s_detail_desc; }
const char *data_detail_labels(void) { return s_detail_labels; }

// --- Subtasks ----------------------------------------------------------------

int data_subtask_count(void) { return s_subs ? s_subs->count : 0; }

void data_clear_subtasks(void) {
  data_subtasks_drop();
  free(s_subs);
  s_subs = NULL;
}

static SubtaskList *new_subtasks(int rows, bool all_or_nothing) {
  SubtaskList *l = alloc_rows(sizeof(SubtaskList), sizeof(Subtask), &rows, all_or_nothing);
  if (l) l->room = rows;
  return l;
}

void data_subtasks_begin(int total) {
  data_subtasks_drop();
  if (total > MAX_SUBTASKS) total = MAX_SUBTASKS;
  if (data_subtask_count() > 0 && total > 0) {
    s_subs_next = new_subtasks(total, true);
    if (s_subs_next) return;
  }
  data_clear_subtasks();
  if (total > 0) s_subs = new_subtasks(total, false);
}

static SubtaskList *incoming_subtasks(void) { return s_subs_next ? s_subs_next : s_subs; }

Subtask *data_subtask_incoming(int i) {
  SubtaskList *l = incoming_subtasks();
  if (!l || i < 0 || i >= l->room) return NULL;
  if (i >= l->count) l->count = i + 1;
  return &l->rows[i];
}

bool data_subtasks_collecting(void) { return s_subs_next != NULL; }

bool data_subtasks_complete(void) {
  SubtaskList *l = incoming_subtasks();
  return !l || l->count >= l->room;
}

void data_subtasks_finish(void) {
  if (!s_subs_next) return;
  free(s_subs);
  s_subs = s_subs_next;
  s_subs_next = NULL;
}

void data_subtasks_drop(void) {
  free(s_subs_next);
  s_subs_next = NULL;
}

Subtask *data_subtask(int i) {
  if (i < 0 || i >= data_subtask_count()) return NULL;
  return &s_subs->rows[i];
}

bool data_remove_subtask_by_id(const char *id) {
  if (!id || !id[0]) return false;
  for (int i = 0; i < data_subtask_count(); i++) {
    if (strcmp(s_subs->rows[i].id, id) == 0) {
      s_subs->count--;
      memmove(&s_subs->rows[i], &s_subs->rows[i + 1], (s_subs->count - i) * sizeof(Subtask));
      return true;
    }
  }
  return false;
}
