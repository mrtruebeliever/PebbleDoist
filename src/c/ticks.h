#pragma once
#include <pebble.h>

// Tasks and subtasks ticked off by a single press, waiting to be completed.
//
// A ticked row stays where it is, crossed out, so the list does not move while
// the user is working through it; ticking it again undoes that, as nothing has
// been sent yet. Once the user has left the watch alone for TICKS_WAIT_MS the
// window on screen completes them all together. Leaving the window does so too,
// which is why one set is enough for the whole app.

#define TICKS_WAIT_MS 4000
#define MAX_TICKS     32

// Ticks `id`, or unticks it. `settle` is called when the wait is over, and has
// to end with ticks_clear(). It is also called first when the set is full.
void ticks_toggle(const char *id, void (*settle)(void));
bool ticks_has(const char *id);
bool ticks_any(void);

// The user did something: start waiting again.
void ticks_restart(void);

void ticks_clear(void);
