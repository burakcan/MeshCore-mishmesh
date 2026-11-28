#ifdef MISHMESH_TOUCH_UI

#include "Wallpaper.h"
#include "Theme.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <mishmesh/core/SdCard.h>

namespace mishmesh {
namespace touch {

// Tuned on the panel: enough blur that nothing in a sheet's background reads
// as a shape. The tint over it comes from the theme.
static const int BLUR_RADIUS = 10;
static const int BLUR_PASSES = 2;

bool Wallpaper::begin(SdCard* sd) {
  _sd = sd;
  _hadCard = sd != nullptr && sd->state() != SdState::NoCard;
  if (_px[0] != nullptr) return true;
  size_t bytes = (size_t)WALLPAPER_MAX_PIXELS * 2;
  _px[0] = (uint16_t*)heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
  _px[1] = (uint16_t*)heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
  _work = (uint16_t*)heap_caps_aligned_alloc(64, (size_t)WALLPAPER_BLUR_WORK * 2, MALLOC_CAP_SPIRAM);
  _thumbs = (uint16_t*)heap_caps_aligned_alloc(64, (size_t)THUMB_PIXELS * 2 * (WALLPAPER_CHOICES - 1),
                                               MALLOC_CAP_SPIRAM);
  if (_px[0] != nullptr && _px[1] != nullptr && _work != nullptr && _thumbs != nullptr) return true;
  heap_caps_free(_px[0]);
  heap_caps_free(_px[1]);
  heap_caps_free(_work);
  heap_caps_free(_thumbs);
  _px[0] = _px[1] = _work = _thumbs = nullptr;
  return false;
}

void Wallpaper::set(WallpaperChoice c) {
  _choice = c;
  rebuild();
}

// lv_conf leaves LVGL's image and header caches off, so a redrawn buffer
// needs no cache drop; the holder only has to invalidate.
static void describe(lv_image_dsc_t& d, uint16_t* px, int w, int h) {
  d.header.magic = LV_IMAGE_HEADER_MAGIC;
  d.header.cf = LV_COLOR_FORMAT_RGB565_SWAPPED;
  d.header.w = (uint32_t)w;
  d.header.h = (uint32_t)h;
  d.header.stride = (uint32_t)w * 2;
  d.data_size = (uint32_t)w * h * 2;
  d.data = (const uint8_t*)px;
}

void Wallpaper::rebuild() {
  _timing = {0, 0};
  int w = (int)lv_display_get_horizontal_resolution(nullptr);
  int h = (int)lv_display_get_vertical_resolution(nullptr);
  if (_px[0] == nullptr || _choice == WallpaperChoice::None || w * h > WALLPAPER_MAX_PIXELS) {
    _shown = WallpaperChoice::None;
    return;
  }
  uint32_t t0 = millis();
  _shown = _choice;
  if (_choice == WallpaperChoice::Custom && !loadCustomWallpaper(_sd, _px[0], w, h)) _shown = WALLPAPER_DEFAULT;
  if (_shown != WallpaperChoice::Custom) drawWallpaperPreset(_shown, _px[0], w, h);
  describe(_sharp, _px[0], w, h);
  _timing.drawMs = millis() - t0;
  blur();
  shadeWallpaper(_px[0], w, h, planWallpaperShade(_px[0], w, h, inks()));
}

static uint32_t rgb(theme::Token t) {
  lv_color_t c = theme::color(t);
  return ((uint32_t)c.red << 16) | ((uint32_t)c.green << 8) | c.blue;
}

WallInks Wallpaper::inks() { return {rgb(theme::Token::OnImage), rgb(theme::Token::OnImageDark)}; }

WallInk Wallpaper::inkAt(const lv_area_t& a) const {
  if (!has()) return WallInk::Light;
  return wallpaperInk(_px[0], (int)_sharp.header.w, (int)_sharp.header.h, a.x1, a.y1, a.x2 + 1, a.y2 + 1, inks());
}

void Wallpaper::blur() {
  uint32_t t0 = millis();
  int w = (int)_sharp.header.w, h = (int)_sharp.header.h;
  blurWallpaper(_px[0], _px[1], _work, w, h, BLUR_RADIUS, BLUR_PASSES, rgb(theme::Token::Surface), theme::frostOpa());
  describe(_blurred, _px[1], w, h);
  _timing.blurMs = millis() - t0;
}

bool Wallpaper::cardReturned() {
  bool card = _sd != nullptr && _sd->state() != SdState::NoCard;
  bool back = card && !_hadCard && _choice == WallpaperChoice::Custom;
  _hadCard = card;
  return back;
}

static uint32_t thumbKey(int w, int h) { return (uint32_t)w << 16 | (uint32_t)h; }

bool Wallpaper::thumbnailSlow(WallpaperChoice c, int w, int h) const {
  if (c != WallpaperChoice::Custom || _sd == nullptr) return false;
  SdState s = _sd->state();
  if (s == SdState::Inserted) return true;
  return s == SdState::Ready && _thumbKey[(int)c - 1] != thumbKey(w, h) && _sd->exists(customWallpaperPath(h > w));
}

const lv_image_dsc_t* Wallpaper::thumbnail(WallpaperChoice c, int w, int h) {
  int slot = (int)c - 1;
  if (_thumbs == nullptr || slot < 0 || slot >= WALLPAPER_CHOICES - 1 || w * h > THUMB_PIXELS) return nullptr;
  // A pulled card takes Custom's picture with it.
  if (c == WallpaperChoice::Custom && (_sd == nullptr || !_sd->ready())) _thumbKey[slot] = 0;
  if (_thumbKey[slot] == thumbKey(w, h)) return &_thumb[slot];
  _thumbKey[slot] = 0;
  uint16_t* px = _thumbs + slot * THUMB_PIXELS;
  bool ok;
  if (c == WallpaperChoice::Custom) {
    int dw = (int)lv_display_get_horizontal_resolution(nullptr);
    int dh = (int)lv_display_get_vertical_resolution(nullptr);
    // The blur's work buffer is idle outside a rebuild.
    ok = loadCustomThumbnail(_sd, px, w, h, dw, dh, (uint32_t*)_work);
  } else {
    ok = drawWallpaperPreset(c, px, w, h);
  }
  if (!ok) return nullptr;
  describe(_thumb[slot], px, w, h);
  _thumbKey[slot] = thumbKey(w, h);
  return &_thumb[slot];
}

Wallpaper& wallpaper() {
  static Wallpaper w;
  return w;
}

}  // namespace touch
}  // namespace mishmesh

#endif
