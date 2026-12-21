#ifdef MISHMESH_TOUCH_UI

#include "ScreenSlide.h"
#include "LvPort.h"
#include "ScrollShift.h"
#include "Theme.h"
#include <esp_heap_caps.h>

namespace mishmesh {
namespace touch {

static lv_display_t* s_disp = nullptr;
static lv_draw_buf_t s_picture;
static bool s_havePicture = false;
static const lv_obj_t* s_in = nullptr;   // the screen sliding in, from prepare until it rests
static bool s_started = false;           // a frame of the slide was drawn
static bool s_full = false;              // the next frame cannot build on the last one
static int32_t s_inX = 0, s_outX = 0;    // as last drawn
static lv_area_t s_moving, s_strip;
static int32_t s_dx = 0;
static bool s_own = false;

static int32_t screenX(const lv_obj_t* scr) {
  lv_area_t c;
  lv_obj_get_coords(scr, &c);
  return c.x1;
}

// Moving a screen invalidates all of it, and a row in it may still be fading
// its press. refreshing() asks for what has to be drawn, so only the status
// bar's share of these is kept.
static void invalidated(lv_event_t* e) {
  lv_area_t* a = lv_event_get_invalidated_area(e);
  if (s_own || a == nullptr || s_in == nullptr) return;
  if (a->y1 >= theme::STATUS_BAR_H) a->y1 = 0, a->x2 = a->x1;
  if (a->y2 >= theme::STATUS_BAR_H) a->y2 = theme::STATUS_BAR_H - 1;
}

static void refreshing(lv_event_t*) {
  lv_obj_t* in = lv_screen_active();
  lv_obj_t* out = lv_display_get_screen_prev(s_disp);
  s_dx = 0;
  if (s_in == nullptr || in != s_in || out == nullptr) return;
  int32_t w = lv_display_get_horizontal_resolution(s_disp), h = lv_display_get_vertical_resolution(s_disp);
  lv_obj_update_layout(in);
  lv_obj_update_layout(out);
  int32_t inX = screenX(in), outX = screenX(out);
  // LVGL steps the two apart by a pixel or two, which would leave a gap.
  if (inX != 0 && outX != 0) {
    outX = inX < 0 ? inX + w : inX - w;
    lv_obj_set_x(out, outX);
    lv_obj_update_layout(out);
  }
  if (!s_started) {
    s_started = true;
    s_inX = inX > 0 ? w : inX < 0 ? -w : 0;
    s_outX = 0;
  }
  int32_t inDx = inX - s_inX, outDx = outX - s_outX;
  lv_area_t all = {0, theme::STATUS_BAR_H, w - 1, h - 1};
  s_moving = all;
  // Both in step, the new one over a still one, or the old one off a still one.
  if (inDx == outDx) s_dx = inDx;
  else if (outDx == 0 && inDx < 0) s_dx = inDx, s_moving.x1 = inX;
  else if (inDx == 0 && outDx > 0) s_dx = outDx, s_moving.x1 = s_outX;
  s_inX = inX;
  s_outX = outX;

  // Under a toast or the like nothing can be moved, nor right after it.
  bool covered = layersDrawOver(all);
  bool moved = inDx != 0 || outDx != 0;
  if (covered || s_full || (moved && s_dx == 0)) {
    s_full = covered;
    s_dx = 0;
    s_own = true;
    lv_obj_invalidate_area(lv_layer_top(), &all);
    s_own = false;
    return;
  }
  s_strip = s_moving;
  if (s_dx < 0) s_strip.x1 = LV_MAX(s_strip.x1, s_strip.x2 + s_dx + 1);
  else s_strip.x2 = LV_MIN(s_strip.x2, s_strip.x1 + s_dx - 1);
}

static void rendering(lv_event_t*) {
  if (s_dx == 0) return;
  lvPortMoveColumns(s_moving, s_dx);
  lvPortCopy(s_strip, s_picture.data, s_picture.header.stride, s_inX);
  s_dx = 0;
}

// LVGL invalidates the resting screen right after this.
static void ended(lv_event_t* e) {
  if (lv_event_get_target(e) == s_in) s_in = nullptr;
}

void screenSlidePrepare(lv_obj_t* scr) {
  if (!s_havePicture || scr == lv_screen_active()) return;
  // One that cuts another short finds it half way across the glass.
  s_full = s_in != nullptr;
  s_in = nullptr;
  // What the tap left to draw (a row's press fading) would hold up the first
  // frame.
  if (!s_full) lv_refr_now(s_disp);
  if (lv_snapshot_take_to_draw_buf(scr, LV_COLOR_FORMAT_RGB565, &s_picture) != LV_RESULT_OK) return;
  // Snapshots have no byte-swapped format, which is what the panel takes.
  lv_draw_sw_rgb565_swap(s_picture.data, s_picture.data_size / 2);
  s_in = scr;
  s_started = false;
  lv_obj_remove_event_cb(scr, ended);
  lv_obj_add_event_cb(scr, ended, LV_EVENT_SCREEN_LOADED, nullptr);
  lv_obj_add_event_cb(scr, ended, LV_EVENT_DELETE, nullptr);
}

void screenSlideBegin(lv_display_t* disp) {
  s_disp = disp;
  int32_t w = lv_display_get_horizontal_resolution(disp), h = lv_display_get_vertical_resolution(disp);
  uint32_t bytes = (uint32_t)w * h * 2;
  void* mem = heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
  s_havePicture = mem != nullptr &&
                  lv_draw_buf_init(&s_picture, w, h, LV_COLOR_FORMAT_RGB565, w * 2, mem, bytes) == LV_RESULT_OK;
  lv_display_add_event_cb(disp, invalidated, LV_EVENT_INVALIDATE_AREA, nullptr);
  lv_display_add_event_cb(disp, refreshing, LV_EVENT_REFR_START, nullptr);
  lv_display_add_event_cb(disp, rendering, LV_EVENT_RENDER_START, nullptr);
}

}  // namespace touch
}  // namespace mishmesh

#endif
