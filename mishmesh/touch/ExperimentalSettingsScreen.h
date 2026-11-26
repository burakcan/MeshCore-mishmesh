#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Low-level mesh knobs.
class ExperimentalSettingsScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _hashValue = nullptr;
  const char* _rows[3] = {};

  static void hashClicked(lv_event_t* e);
  static void hashPicked(void* ctx, int row);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
