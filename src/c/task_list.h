#pragma once
#include <pebble.h>

// How a task list behaves: a real project (has an "add task" row), the virtual
// "Vandaag" list, or a label-filtered list. Today/Label lists have no add row
// (no single target project to add into).
typedef enum {
  TASK_LIST_PROJECT,
  TASK_LIST_TODAY,
  TASK_LIST_LABEL,
  TASK_LIST_SUBTASKS,   // of one task; the "add task" row adds a subtask there
} TaskListMode;

// Pushes the task list for one list. `list_id` is the Todoist project id, or
// TODAY_PROJECT_ID for Vandaag, or the "label:<name>" sentinel for a label list.
// `title` is shown as the header.
void task_list_push(const char *list_id, const char *title, TaskListMode mode);

// For the detail view, which is on top of the list its task is in: shows the
// subtasks of `child`, one of the subtasks of `parent`. BACK then goes through the
// subtasks of `parent` to that list.
void task_list_open_nested(const char *parent_id, const char *parent_title,
                           const char *child_id, const char *child_title);

void task_list_reload(void);
bool task_list_is_shown(void);
void task_list_minute(void);   // call every minute: Vandaag marks the current task

// Raw touch, forwarded from the app-wide subscription while this window is on top.
bool task_list_is_top(void);
void task_list_handle_touch(const TouchEvent *event);
void task_list_destroy(void);
