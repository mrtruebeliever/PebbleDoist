#include "ticks.h"
#include "data.h"
#include "touch_nav.h"

static char      s_ids[MAX_TICKS][TASK_ID_LEN];
static int       s_count = 0;
static AppTimer *s_timer = NULL;
static void    (*s_settle)(void) = NULL;

static int index_of(const char *id) {
  if (!id || !id[0]) { return -1; }
  for (int i = 0; i < s_count; i++) {
    if (strcmp(s_ids[i], id) == 0) { return i; }
  }
  return -1;
}

static void stop(void) {
  if (s_timer) { app_timer_cancel(s_timer); s_timer = NULL; }
}

static void waited(void *ctx) {
  s_timer = NULL;
  // Not while a finger is dragging the list.
  if (touch_nav_dragging()) { ticks_restart(); return; }
  if (s_count > 0 && s_settle) { s_settle(); }
}

bool ticks_has(const char *id) { return index_of(id) >= 0; }
bool ticks_any(void)           { return s_count > 0; }

void ticks_restart(void) {
  stop();
  if (s_count > 0) { s_timer = app_timer_register(TICKS_WAIT_MS, waited, NULL); }
}

void ticks_toggle(const char *id, void (*settle)(void)) {
  if (!id || !id[0]) { return; }
  int i = index_of(id);
  if (i >= 0) {
    s_count--;
    for (; i < s_count; i++) { memcpy(s_ids[i], s_ids[i + 1], TASK_ID_LEN); }
  } else {
    char copy[TASK_ID_LEN];   // `id` may point into the list that settle() changes
    strncpy(copy, id, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';
    if (s_count == MAX_TICKS && s_settle) { s_settle(); }
    memcpy(s_ids[s_count++], copy, TASK_ID_LEN);
  }
  s_settle = settle;
  ticks_restart();
}

void ticks_clear(void) {
  stop();
  s_count = 0;
}
