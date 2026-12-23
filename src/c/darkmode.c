#include "darkmode.h"
#include <pebble_process_info.h>

extern const PebbleProcessInfo __pbl_app_info;   // the start of the app in memory

bool dark_mode_known(void) {
  WatchInfoVersion v = watch_info_get_firmware_version();
  return v.major > 4 || (v.major == 4 && v.minor >= 47);   // older: the table is shorter
}

bool dark_mode_on(void) {
  if (!dark_mode_known()) return false;
  // the watch writes the address of its table at this place in the app
  const uint8_t *app = (const uint8_t *)&__pbl_app_info;
  bool (*const *table)(void) = *(bool (*const *const *)(void))(app + __pbl_app_info.sym_table_addr);
  return table[DARK_MODE_PEEK_INDEX]();
}
