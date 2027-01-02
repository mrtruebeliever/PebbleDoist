#pragma once
#include <pebble.h>

// The most of each the watch takes. The task list and the subtasks are as big as
// they need to be (data.c); the rest has a fixed size.
#define MAX_PROJECTS    16
#define MAX_TASKS       64
#define MAX_LABELS      32
#define MAX_SUBTASKS    24   // subtasks shown for the open task's detail view
#define PROJ_ID_LEN     24   // Todoist project id (v2 ~10 digits; room to spare)
#define PROJ_NAME_LEN   32
#define TASK_ID_LEN     24   // Todoist task id
#define TASK_TITLE_LEN  128  // full task text for the detail view (was 64)
#define TASK_DUE_LEN    32   // short human-readable due label, e.g. "26 jul 08:00"
#define LABEL_NAME_LEN  32   // Todoist label name
#define SUB_TITLE_LEN   96   // subtask text (shorter than a task's: MAX_SUBTASKS of them)
#define MAX_SECTIONS    16   // Todoist sections of the open project
#define SECTION_NAME_LEN 32
#define SECTION_ID_LEN  24

// A list id can be a project id, TODAY_PROJECT_ID, or the "label:<name>" sentinel
// used by the label-filtered task view, so it must hold "label:" + a label name.
#define LIST_ID_LEN     48

// On-demand task detail (description + labels), fetched when the detail view opens.
// Not part of Task (would blow the 256 B per-record persist cap) and never cached.
#define DETAIL_DESC_LEN   512
#define DETAIL_LABELS_LEN 160

// Load state of the currently-displayed list (projects or tasks).
#define LOAD_LOADING       0
#define LOAD_OK            1
#define LOAD_ERROR         2  // fetch failed (network / token)
#define LOAD_UNCONFIGURED  3  // no token / no projects selected

// Sentinel project id for the virtual "Vandaag" list (today | overdue).
#define TODAY_PROJECT_ID "today"

// Followed by a task's id: the list of its subtasks (mirrors levels.js).
#define SUBTASKS_PREFIX "sub:"

// One Todoist project shown on the watch (from the user's selection).
typedef struct {
  char id[PROJ_ID_LEN];
  char name[PROJ_NAME_LEN];
  int  task_count;
} Project;

// One open task of the currently-viewed list. Todoist subtasks are tasks with a
// parent, and have a list of their own; a parent only carries the number of open
// subtasks it has, shown as a counter on its row.
typedef struct {
  char    id[TASK_ID_LEN];
  char    title[TASK_TITLE_LEN];
  char    due[TASK_DUE_LEN];   // "" when the task has no due date
  bool    done;
  uint8_t sub_count;           // open subtasks (0 = none)
} Task;

// When a task of the Vandaag list is planned.
#define MINUTES_WHOLE_DAY (-1)
typedef struct {
  uint32_t start;    // a time_t in half the room; 0 = not known, local midnight for a whole-day task
  int16_t  minutes;  // how long it takes; 0 = Todoist has no length for it
} TaskTime;

// One open subtask of the task whose detail view is open.
typedef struct {
  char    id[TASK_ID_LEN];
  char    title[SUB_TITLE_LEN];
  uint8_t sub_count;           // open subtasks of its own
} Subtask;

// One Todoist label shown in the label-filter list.
typedef struct {
  char name[LABEL_NAME_LEN];
} Label;

// --- Load state --------------------------------------------------------------
int  data_load_state(void);
void data_set_load_state(int s);
// Called when a load has sat in LOAD_LOADING too long and has been dropped to
// LOAD_ERROR; the app registers its redraw here.
void data_set_stall_callback(void (*cb)(void));

// --- Vandaag count -----------------------------------------------------------
// Open tasks in the Vandaag list as the phone last reported them (with the
// project list, and with every Vandaag load). -1 until it has this session.
int  data_today_count(void);
void data_set_today_count(int n);

// --- Projects ----------------------------------------------------------------
int      data_project_count(void);
void     data_set_project_count(int n);   // clamps to MAX_PROJECTS
void     data_clear_projects(void);
Project *data_project(int i);             // by index, NULL if out of range

// --- Tasks of the currently-viewed list --------------------------------------
int   data_task_count(void);
void  data_clear_tasks(void);
Task *data_task(int i);                   // by index, NULL if out of range
bool  data_remove_task_by_id(const char *id);  // optimistic removal; true if found
// Vandaag only. Beside the task rather than in it, for the same reason as the
// sections below: the saved list of earlier versions stays readable.
TaskTime data_task_time(int i);

// --- A list coming in from the phone -----------------------------------------
// The phone sends a list as a head with its size, then one task per message.
// Over an empty list the rows appear as they arrive. Over a list that is on
// screen they are collected on the side, and data_tasks_finish() swaps them in
// at once: the old rows stay put until then. Without the memory for that, the
// old rows make way and the new ones appear as they arrive; a list that does not
// fit even then is cut short.
void  data_tasks_begin(int total);
Task *data_task_incoming(int i);          // the record to fill in, NULL if out of range
void  data_set_incoming_section(int i, int section);
void  data_set_incoming_time(int i, TaskTime time);
bool  data_tasks_collecting(void);        // being collected on the side
bool  data_tasks_complete(void);          // the last one is in
void  data_tasks_finish(void);
void  data_tasks_drop(void);              // forget what has been collected so far

// --- Sections of the currently-viewed project --------------------------------
// A project's tasks arrive grouped by Todoist section: the unsectioned ones
// first, then each section in its Todoist order. A task's section is 0 (none)
// or 1..data_section_count(). Kept beside the tasks rather than in Task, so the
// persisted Vandaag cache keeps its record size. Cleared with the tasks.
int         data_section_count(void);
// For the list coming in. Names and ids separated by '\n'; states is one '0' or '1' (folded) per section.
void        data_set_sections(const char *names, const char *ids, const char *states);
const char *data_section_name(int section);          // 1-based; "" if out of range
const char *data_section_id(int section);            // 1-based; "" if out of range
bool        data_section_collapsed(int section);
// By id: on the list shown and on one coming in alike.
void        data_set_section_collapsed(const char *section_id, bool collapsed);
int         data_section_task_count(int section);    // its tasks that have arrived
int         data_task_section(int i);

// --- Labels (label-filter list) ----------------------------------------------
int    data_label_count(void);
void   data_labels_begin(int total);      // empty, with room for this many
void   data_set_label_count(int n);       // clamps to that room
void   data_clear_labels(void);           // and gives the memory back
Label *data_label(int i);                 // by index, NULL if out of range

// --- On-demand task detail ---------------------------------------------------
// Holds the description + labels of the task whose detail view is open. Filled by
// config_inbox_received from the phone's reply; read by the detail window.
void        data_set_task_detail(const char *id, const char *desc, const char *labels);
void        data_clear_task_detail(void); // marks the detail "not ready" (awaiting reply)
bool        data_detail_ready(void);      // true once a reply has arrived
const char *data_detail_id(void);
const char *data_detail_desc(void);
const char *data_detail_labels(void);     // comma-separated label names

// --- Subtasks of the task whose detail view is open --------------------------
// Streamed by the phone alongside the detail reply; cleared when a new detail is
// requested. Only open subtasks are sent (a completed one drops off the list).
int      data_subtask_count(void);
void     data_clear_subtasks(void);
// Coming in from the phone, the same way as the tasks above.
void     data_subtasks_begin(int total);
Subtask *data_subtask_incoming(int i);
bool     data_subtasks_collecting(void);
bool     data_subtasks_complete(void);
void     data_subtasks_finish(void);
void     data_subtasks_drop(void);
Subtask *data_subtask(int i);             // by index, NULL if out of range
bool     data_remove_subtask_by_id(const char *id);  // optimistic removal
