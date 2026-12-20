#ifdef MISHMESH_TOUCH_UI

#include "ScreenSlide.h"
#include "LvPort.h"
#include "ScrollShift.h"
#include "Theme.h"

namespace mishmesh {
namespace touch {

static lv_display_t* s_disp = nullptr;
static const lv_obj_t* s_in = nullptr;   // the screen coming up, while one slides
static int32_t s_inX = 0, s_outX = 0;    // as last drawn
static lv_area_t s_moving;
static int32_t s_dx = 0;
static bool s_own = false;

static int32_t screenX(const lv_obj_t* scr) {
  lv_area_t c;
  lv_obj_get_coords(scr, &c);
  return c.x1;
}

static void invalidate(const lv_area_t& a) {
  s_own = true;
  lv_obj_invalidate_area(lv_layer_top(), &a);
  s_own = false;
}

// Moving a screen invalidates all of it, before and after. refreshing() adds
// what really has to be drawn, so that shrinks to the status bar.
static void invalidated(lv_event_t* e) {
  lv_area_t* a = lv_event_get_invalidated_area(e);
  if (s_own || a == nullptr || lv_display_get_screen_prev(s_disp) == nullptr) return;
  if (a->y1 == 0 && a->y2 == lv_display_get_vertical_resolution(s_disp) - 1) a->y2 = theme::STATUS_BAR_H - 1;
}

static void refreshing(lv_event_t*) {
  lv_obj_t* in = lv_screen_active();
  lv_obj_t* out = lv_display_get_screen_prev(s_disp);
  s_dx = 0;
  if (in == nullptr || out == nullptr) {
    s_in = nullptr;
    return;
  }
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
  if (s_in != in) {
    s_in = in;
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

  if (s_dx == 0 || layersDrawOver(all)) {
    s_dx = 0;
    invalidate(all);
    return;
  }
  lv_area_t strip = s_moving;
  if (s_dx < 0) strip.x1 = LV_MAX(strip.x1, strip.x2 + s_dx + 1);
  else strip.x2 = LV_MIN(strip.x2, strip.x1 + s_dx - 1);
  invalidate(strip);
}

static void rendering(lv_event_t*) {
  if (s_dx != 0) lvPortMoveColumns(s_moving, s_dx);
  s_dx = 0;
}

void screenSlideBegin(lv_display_t* disp) {
  s_disp = disp;
  lv_display_add_event_cb(disp, invalidated, LV_EVENT_INVALIDATE_AREA, nullptr);
  lv_display_add_event_cb(disp, refreshing, LV_EVENT_REFR_START, nullptr);
  lv_display_add_event_cb(disp, rendering, LV_EVENT_RENDER_START, nullptr);
}

}  // namespace touch
}  // namespace mishmesh

#endif
