#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Brightness and the theme live in the drawer; this holds what does not.
class DisplaySettingsScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  Nav* _nav = nullptr;

  static void lockToggled(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
