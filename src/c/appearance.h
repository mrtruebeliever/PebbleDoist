#pragma once
#include <pebble.h>

// Light or dark background: the phone setting BACKGROUND, and the colours that
// go with it. Bars and rows in the accent colour keep their black text in both.
enum { BACKGROUND_LIGHT, BACKGROUND_DARK, BACKGROUND_WATCH, BACKGROUND_COUNT };

#if defined(PBL_PLATFORM_APLITE)
// The first Pebble has too little memory left for this: always light.
#define appearance_init(key, redraw) ((void)(redraw))
#define appearance_set(background)   ((void)(background))
#define appearance_tick()
#define appearance_ink(icon)
static inline bool appearance_dark(void) { return false; }
#else
// Reads the stored setting (default: light). `redraw` runs when the watch's own
// Dark Mode turns the app over while it is open.
void appearance_init(uint32_t persist_key, void (*redraw)(void));
// The setting as it comes from the phone; stores it.
void appearance_set(int background);
// Call every minute: with BACKGROUND_WATCH a schedule can switch the watch.
void appearance_tick(void);

bool appearance_dark(void);

// Gives a one-colour icon (black in the resource) the text colour.
void appearance_ink(GBitmap *icon);
#endif

static inline GColor color_bg(void) { return appearance_dark() ? GColorBlack : GColorWhite; }
static inline GColor color_fg(void) { return appearance_dark() ? GColorWhite : GColorBlack; }
// Secondary text: grey, or on black-and-white the text colour.
static inline GColor color_dim(void) {
  return PBL_IF_COLOR_ELSE(appearance_dark() ? GColorLightGray : GColorDarkGray, color_fg());
}
// Separator lines and other marks that should stay in the background.
static inline GColor color_line(void) {
  return appearance_dark() ? GColorDarkGray : GColorLightGray;
}
