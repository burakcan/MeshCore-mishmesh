#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Redrawing a full list takes about twice as long as a frame should. While
// one scrolls, most of its pixels only move: they are moved in the frame
// buffer, and just the strip that came into view and the scrollbar are drawn.
void scrollShiftBegin(lv_display_t* disp);

// For a vertical list that lies on a flat background.
void shiftOnScroll(lv_obj_t* list);

// Whether the layers above the screens draw anything over a.
bool layersDrawOver(const lv_area_t& a);

}  // namespace touch
}  // namespace mishmesh

#endif
