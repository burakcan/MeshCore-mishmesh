#ifdef MISHMESH_TOUCH_UI

#include "ScrollShift.h"
#include "LvPort.h"
#include <string.h>

namespace mishmesh {
namespace touch {

static const int SCROLLBAR_W = 8;

static lv_display_t* s_disp = nullptr;
static lv_obj_t* s_list = nullptr;   // scrolled last
static int32_t s_listY = 0;
static lv_area_t s_area;             // what shows of it
static int32_t s_moved = 0;          // since the last frame
static bool s_scrolled = false;      // LVGL invalidates the list next
static bool s_own = false;
// Small things on top of the list: a banner, a chat's jump button. They stay
// put, so the patch each was dragged along is drawn again.
static const int MAX_OVER = 2;
static lv_area_t s_over[MAX_OVER];
static int s_overCount = 0;
// Something in the list changed since the last frame. Its old pixels must not
// be moved elsewhere, so a scroll after it draws the whole list.
static bool s_stale = false;

static bool meet(const lv_area_t& a, const lv_area_t& b) {
  return a.x1 <= b.x2 && a.x2 >= b.x1 && a.y1 <= b.y2 && a.y2 >= b.y1;
}

// Notes what o draws over a. A see-through box, like the app
// drawer's holder, only counts for what is in it.
static void noteOver(const lv_obj_t* o, const lv_area_t& a) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
  if (lv_obj_check_type(o, &lv_obj_class) && lv_obj_get_style_bg_opa(o, LV_PART_MAIN) == LV_OPA_TRANSP &&
      lv_obj_get_style_border_width(o, LV_PART_MAIN) == 0) {
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) noteOver(lv_obj_get_child(o, i), a);
    return;
  }
  lv_area_t c;
  lv_obj_get_coords(o, &c);
  if (!meet(c, a)) return;
  if (s_overCount < MAX_OVER) s_over[s_overCount] = c;
  s_overCount++;
}

static void noteLayers(const lv_area_t& a) {
  s_overCount = 0;
  noteOver(lv_layer_top(), a);
  noteOver(lv_layer_sys(), a);
}

bool layersDrawOver(const lv_area_t& a) {
  noteLayers(a);
  return s_overCount > 0;
}

// False when what lies over the list changed, or is too much for moving its
// pixels to pay.
static bool findOver(const lv_obj_t* list, const lv_area_t& a) {
  lv_area_t was[MAX_OVER];
  int wasCount = s_overCount;
  memcpy(was, s_over, sizeof(was));
  noteLayers(a);
  for (const lv_obj_t* o = list; lv_obj_get_parent(o) != nullptr; o = lv_obj_get_parent(o)) {
    const lv_obj_t* parent = lv_obj_get_parent(o);
    for (uint32_t i = lv_obj_get_index(o) + 1; i < lv_obj_get_child_count(parent); i++)
      noteOver(lv_obj_get_child(parent, i), a);
  }
  if (s_overCount > MAX_OVER || s_overCount != wasCount) return false;
  if (memcmp(was, s_over, s_overCount * sizeof(s_over[0])) != 0) return false;
  uint32_t size = 0;
  for (int i = 0; i < s_overCount; i++) size += lv_area_get_size(&s_over[i]);
  return size < lv_area_get_size(&a) / 4;
}

// A change to something over the list, like a button fading in, leaves the
// list's own pixels good.
static bool isOver(const lv_area_t& a) {
  for (int i = 0; i < s_overCount && i < MAX_OVER; i++) {
    const lv_area_t& o = s_over[i];
    if (a.x1 >= o.x1 && a.x2 <= o.x2 && a.y1 >= o.y1 && a.y2 <= o.y2) return true;
  }
  return false;
}

static void visibleArea(const lv_obj_t* list, lv_area_t& a) {
  lv_obj_get_coords(list, &a);
  int32_t w = lv_display_get_horizontal_resolution(s_disp), h = lv_display_get_vertical_resolution(s_disp);
  if (a.x1 < 0) a.x1 = 0;
  if (a.y1 < 0) a.y1 = 0;
  if (a.x2 >= w) a.x2 = w - 1;
  if (a.y2 >= h) a.y2 = h - 1;
}

static void scrolled(lv_event_t* e) {
  lv_obj_t* list = (lv_obj_t*)lv_event_get_current_target(e);
  if (list != lv_event_get_target(e)) return;
  int32_t y = lv_obj_get_scroll_y(list);
  bool known = list == s_list;
  int32_t dy = s_listY - y;
  s_listY = y;
  if (!known) {
    if (s_moved != 0) lv_obj_invalidate(s_list);
    s_list = list;
    visibleArea(list, s_area);
    s_moved = 0;
    s_stale = true;
    return;
  }
  visibleArea(list, s_area);
  if (s_area.x1 > s_area.x2 || s_area.y1 > s_area.y2 || lv_obj_get_screen(list) != lv_screen_active() ||
      lv_display_get_screen_prev(s_disp) != nullptr || !findOver(list, s_area))
    s_stale = true;
  s_moved = s_stale ? 0 : s_moved + dy;
  s_scrolled = true;
}

static void invalidated(lv_event_t* e) {
  lv_area_t* a = lv_event_get_invalidated_area(e);
  if (s_own || a == nullptr || s_list == nullptr) return;
  bool whole = a->x1 <= s_area.x1 && a->x2 >= s_area.x2 && a->y1 <= s_area.y1 && a->y2 >= s_area.y2;
  if (!s_scrolled || !whole) {
    bool scrollbar = a->x1 > s_area.x2 - SCROLLBAR_W;
    if (!scrollbar && meet(*a, s_area) && !isOver(*a)) s_stale = true;
    return;
  }
  s_scrolled = false;
  int32_t h = lv_area_get_height(&s_area), step = s_moved < 0 ? -s_moved : s_moved;
  if (s_stale || step >= h) {
    s_moved = 0;
    s_stale = true;
    return;
  }
  lv_area_t bar = s_area;
  bar.x1 = bar.x2 - SCROLLBAR_W + 1;
  s_own = true;
  lv_obj_invalidate_area(s_list, &bar);
  for (int i = 0; i < s_overCount; i++) {
    lv_area_t patch = s_over[i];
    patch.y1 -= step;
    patch.y2 += step;
    lv_obj_invalidate_area(s_list, &patch);
  }
  s_own = false;
  *a = s_area;
  if (step == 0) *a = bar;
  else if (s_moved < 0) a->y1 = a->y2 - step + 1;
  else a->y2 = a->y1 + step - 1;
}

static void rendering(lv_event_t*) {
  if (s_moved != 0) {
    lv_area_t body = s_area;
    body.x2 -= SCROLLBAR_W;
    lvPortMoveRows(body, s_moved);
  }
  s_moved = 0;
  s_stale = false;
}

static void deleted(lv_event_t* e) {
  if (s_list != lv_event_get_target(e)) return;
  s_list = nullptr;
  s_moved = 0;
}

void scrollShiftBegin(lv_display_t* disp) {
  s_disp = disp;
  lv_display_add_event_cb(disp, invalidated, LV_EVENT_INVALIDATE_AREA, nullptr);
  lv_display_add_event_cb(disp, rendering, LV_EVENT_RENDER_START, nullptr);
}

void shiftOnScroll(lv_obj_t* list) {
  lv_obj_add_event_cb(list, scrolled, LV_EVENT_SCROLL, nullptr);
  lv_obj_add_event_cb(list, deleted, LV_EVENT_DELETE, nullptr);
}

}  // namespace touch
}  // namespace mishmesh

#endif
