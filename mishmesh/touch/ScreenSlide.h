#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Two whole screens take four frames' time to draw. The one coming up is
// drawn once, before it moves, and a slide only copies pixels: what already
// shows moves in the frame buffer and the strip that came into view is filled
// from that picture. LVGL still runs the animation, draws the status bar over
// it, and draws the resting screen in full when it ends.
void screenSlideBegin(lv_display_t* disp);
// Right before scr is loaded with one of LVGL's horizontal slides, whose clock
// starts then.
void screenSlidePrepare(lv_obj_t* scr);

}  // namespace touch
}  // namespace mishmesh

#endif
