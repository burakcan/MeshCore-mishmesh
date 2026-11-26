#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The Settings app: one row per section, each opening that section's screen.
class SettingsScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  Nav* _nav = nullptr;

  static void backClicked(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
