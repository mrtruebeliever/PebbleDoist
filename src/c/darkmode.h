#pragma once
#include <pebble.h>

// The dark mode of the watch (Settings > Themes), for apps built with SDK 4.44.
// PebbleOS 4.47 has dark_mode_service_peek(), but that SDK does not know it yet, and an app
// built with a newer SDK no longer runs on older watches. So the function is taken straight
// from the table with which the watch hands its functions to every app. New functions are only
// ever added at the end of that table, so the place stays the same (checked in 4.47.0-4.48.3).
// Once this app is built with an SDK that has it: use dark_mode_service_peek() itself.
#define DARK_MODE_PEEK_INDEX 684

bool dark_mode_known(void);     // can this watch tell?
bool dark_mode_on(void);        // false when it cannot
