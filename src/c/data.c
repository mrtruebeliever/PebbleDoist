#include "data.h"

static Project s_projects[MAX_PROJECTS];
static int     s_project_count = 0;

static Task    s_tasks[MAX_TASKS];
static int     s_task_count = 0;
static uint8_t s_task_section[MAX_TASKS];

static char    s_sections[MAX_SECTIONS][SECTION_NAME_LEN];
static char    s_section_ids[MAX_SECTIONS][SECTION_ID_LEN];
static bool    s_section_collapsed[MAX_SECTIONS];
static int     s_section_count = 0;

static Label   s_labels[MAX_LABELS];
static int     s_label_count = 0;

static Subtask s_subtasks[MAX_SUBTASKS];
static int     s_subtask_count = 0;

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

int data_task_count(void) { return s_task_count; }

void data_set_task_count(int n) {
  if (n < 0) n = 0;
  if (n > MAX_TASKS) n = MAX_TASKS;
  s_task_count = n;
}

void data_clear_tasks(void) {
  s_task_count = 0;
  memset(s_tasks, 0, sizeof(s_tasks));
  memset(s_task_section, 0, sizeof(s_task_section));
  s_section_count = 0;
}

Task *data_task(int i) {
  if (i < 0 || i >= MAX_TASKS) return NULL;
  return &s_tasks[i];
}

bool data_remove_task_by_id(const char *id) {
  if (!id || !id[0]) return false;
  for (int i = 0; i < s_task_count; i++) {
    if (strcmp(s_tasks[i].id, id) == 0) {
      for (int j = i; j < s_task_count - 1; j++) {
        s_tasks[j] = s_tasks[j + 1];
        s_task_section[j] = s_task_section[j + 1];
      }
      s_task_count--;
      memset(&s_tasks[s_task_count], 0, sizeof(Task));
      s_task_section[s_task_count] = 0;
      return true;
    }
  }
  return false;
}

// --- Sections ----------------------------------------------------------------

int data_section_count(void) { return s_section_count; }

// Splits '\n'-separated text over `rows` strings of `size` bytes; returns how many.
static int split_lines(const char *joined, char *out, int rows, size_t size) {
  memset(out, 0, rows * size);
  if (!joined || !joined[0]) return 0;
  int n = 0;
  const char *p = joined;
  while (n < rows) {
    const char *end = strchr(p, '\n');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    if (len > size - 1) len = size - 1;
    memcpy(out + n * size, p, len);
    n++;
    if (!end) break;
    p = end + 1;
  }
  return n;
}

void data_set_sections(const char *names, const char *ids, const char *states) {
  s_section_count = split_lines(names, s_sections[0], MAX_SECTIONS, SECTION_NAME_LEN);
  split_lines(ids, s_section_ids[0], MAX_SECTIONS, SECTION_ID_LEN);
  size_t n = states ? strlen(states) : 0;
  for (size_t i = 0; i < MAX_SECTIONS; i++) {
    s_section_collapsed[i] = i < n && states[i] == '1';
  }
}

const char *data_section_name(int section) {
  if (section < 1 || section > s_section_count) return "";
  return s_sections[section - 1];
}

const char *data_section_id(int section) {
  if (section < 1 || section > s_section_count) return "";
  return s_section_ids[section - 1];
}

bool data_section_collapsed(int section) {
  return section >= 1 && section <= s_section_count && s_section_collapsed[section - 1];
}

void data_set_section_collapsed(int section, bool collapsed) {
  if (section < 1 || section > s_section_count) return;
  s_section_collapsed[section - 1] = collapsed;
}

int data_section_task_count(int section) {
  int n = 0;
  for (int i = 0; i < s_task_count; i++) {
    if (s_task_section[i] == section) n++;
  }
  return n;
}

int data_task_section(int i) {
  if (i < 0 || i >= MAX_TASKS) return 0;
  return s_task_section[i];
}

void data_set_task_section(int i, int section) {
  if (i < 0 || i >= MAX_TASKS) return;
  if (section < 0 || section > MAX_SECTIONS) section = 0;
  s_task_section[i] = (uint8_t)section;
}

// --- Labels ------------------------------------------------------------------

int data_label_count(void) { return s_label_count; }

void data_set_label_count(int n) {
  if (n < 0) n = 0;
  if (n > MAX_LABELS) n = MAX_LABELS;
  s_label_count = n;
}

void data_clear_labels(void) {
  s_label_count = 0;
  memset(s_labels, 0, sizeof(s_labels));
}

Label *data_label(int i) {
  if (i < 0 || i >= MAX_LABELS) return NULL;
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

int data_subtask_count(void) { return s_subtask_count; }

void data_set_subtask_count(int n) {
  if (n < 0) n = 0;
  if (n > MAX_SUBTASKS) n = MAX_SUBTASKS;
  s_subtask_count = n;
}

void data_clear_subtasks(void) {
  s_subtask_count = 0;
  memset(s_subtasks, 0, sizeof(s_subtasks));
}

Subtask *data_subtask(int i) {
  if (i < 0 || i >= MAX_SUBTASKS) return NULL;
  return &s_subtasks[i];
}

Subtask *data_subtask_by_id(const char *id) {
  if (!id || !id[0]) return NULL;
  for (int i = 0; i < s_subtask_count; i++) {
    if (strcmp(s_subtasks[i].id, id) == 0) return &s_subtasks[i];
  }
  return NULL;
}

bool data_remove_subtask_by_id(const char *id) {
  if (!id || !id[0]) return false;
  for (int i = 0; i < s_subtask_count; i++) {
    if (strcmp(s_subtasks[i].id, id) == 0) {
      for (int j = i; j < s_subtask_count - 1; j++) {
        s_subtasks[j] = s_subtasks[j + 1];
      }
      s_subtask_count--;
      memset(&s_subtasks[s_subtask_count], 0, sizeof(Subtask));
      return true;
    }
  }
  return false;
}
