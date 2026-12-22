#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// What Home and the lock screen both show at a glance, bound to State.

void glanceClock(lv_obj_t* parent, int marginTop);
// Fills card with the unread title and preview. It shows only while there are
// unread messages.
void glanceUnread(lv_obj_t* card, int marginTop, int padVer);

}  // namespace touch
}  // namespace mishmesh

#endif
