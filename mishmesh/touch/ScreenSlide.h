#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Two whole screens take four frames' time to draw. While one slides in or
// out, what already shows is moved in the frame buffer, and only the strip
// that came into view and the status bar are drawn. LVGL still runs the
// animation, and draws the resting screen in full when it ends.
void screenSlideBegin(lv_display_t* disp);

}  // namespace touch
}  // namespace mishmesh

#endif
