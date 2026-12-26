#include "LvPort.h"
#include "ScreenSlide.h"
#include "ScrollShift.h"
#include <Arduino.h>
#include <vector>

// LvPort for the page: LVGL draws a whole RGB565 frame here and the page
// copies it to a canvas. No panel, bus or push task.
static std::vector<uint8_t> s_frame;
static lv_display_t* s_disp = nullptr;
static bool s_active = true;
static bool s_down = false;
static int s_x = 0, s_y = 0;

extern "C" uint8_t* lvPortWebPixels() { return s_frame.data(); }
void lvPortWebTouch(bool down, int x, int y) {
  s_down = down;
  s_x = x < 0 ? 0 : x > 319 ? 319 : x;
  s_y = y < 0 ? 0 : y > 239 ? 239 : y;
}

namespace mishmesh {
namespace touch {

static void flushCb(lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); }
static uint32_t tickCb() { return millis(); }
static void touchCb(lv_indev_t*, lv_indev_data_t* data) {
  data->point.x = s_x;
  data->point.y = s_y;
  data->state = s_down && s_active ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

bool lvPortBegin(lgfx::LGFX_Device*, int w, int h) {
  s_frame.resize((size_t)w * h * 2);
  lv_init();
  lv_tick_set_cb(tickCb);
  s_disp = lv_display_create(w, h);
  lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_display_set_flush_cb(s_disp, flushCb);
  lv_display_set_buffers(s_disp, s_frame.data(), nullptr, s_frame.size(), LV_DISPLAY_RENDER_MODE_DIRECT);
  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchCb);
  return true;
}

void lvPortLoop() {
  if (s_active) lv_timer_handler();
}

void lvPortSetActive(bool on) {
  if (!on) lv_indev_reset(nullptr, nullptr);
  if (on && !s_active) lv_obj_invalidate(lv_screen_active());
  s_active = on;
}

bool lvPortReadTouch(int& x, int& y) { x = s_x; y = s_y; return s_down; }
bool lvPortSetRotation(int q) { return q == 0; }

void scrollShiftBegin(lv_display_t*) {}
void shiftOnScroll(lv_obj_t*) {}
void screenSlidePrepare(lv_obj_t*) {}

}  // namespace touch
}  // namespace mishmesh
