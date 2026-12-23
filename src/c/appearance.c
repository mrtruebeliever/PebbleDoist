#include "appearance.h"
#include "darkmode.h"

#if !defined(PBL_PLATFORM_APLITE)

static uint32_t s_key;
static int      s_background = BACKGROUND_LIGHT;
static bool     s_dark;
static void   (*s_redraw)(void);

static bool wanted(void) {
  if (s_background == BACKGROUND_DARK) return true;
#if defined(PBL_PLATFORM_EMERY) || defined(PBL_PLATFORM_GABBRO) || defined(PBL_PLATFORM_FLINT)
  // The place of the function was only checked on these three (see darkmode.h).
  if (s_background == BACKGROUND_WATCH) return dark_mode_known() && dark_mode_on();
#endif
  return false;
}

void appearance_init(uint32_t persist_key, void (*redraw)(void)) {
  s_key = persist_key;
  s_redraw = redraw;
  int v = persist_exists(s_key) ? persist_read_int(s_key) : BACKGROUND_LIGHT;
  s_background = (v >= 0 && v < BACKGROUND_COUNT) ? v : BACKGROUND_LIGHT;
  s_dark = wanted();
}

void appearance_set(int background) {
  if (background < 0 || background >= BACKGROUND_COUNT) return;
  s_background = background;
  persist_write_int(s_key, background);
  s_dark = wanted();
}

void appearance_tick(void) {
  bool dark = wanted();
  if (dark == s_dark) return;
  s_dark = dark;
  if (s_redraw) s_redraw();
}

bool appearance_dark(void) { return s_dark; }

static GColor inked(GColor c) {
  GColor ink = color_fg();
  ink.a = c.a;
  return c.a ? ink : c;
}

void appearance_ink(GBitmap *icon) {
  if (!icon) return;
  int n = 0;
  switch (gbitmap_get_format(icon)) {
    case GBitmapFormat1BitPalette: n = 2;  break;
    case GBitmapFormat2BitPalette: n = 4;  break;
    case GBitmapFormat4BitPalette: n = 16; break;
    case GBitmapFormat8Bit: {
      GRect b = gbitmap_get_bounds(icon);
      uint8_t *data = gbitmap_get_data(icon);
      int stride = gbitmap_get_bytes_per_row(icon);
      for (int y = 0; y < b.size.h; y++) {
        GColor *row = (GColor *)(data + y * stride);
        for (int x = 0; x < b.size.w; x++) row[x] = inked(row[x]);
      }
      return;
    }
    default: return;
  }
  GColor *palette = gbitmap_get_palette(icon);
  for (int i = 0; palette && i < n; i++) palette[i] = inked(palette[i]);
}

#endif
