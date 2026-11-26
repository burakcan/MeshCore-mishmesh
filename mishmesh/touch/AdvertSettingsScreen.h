#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Device name and whether adverts carry the position.
class AdvertSettingsScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _nameValue = nullptr;

  static void nameClicked(lv_event_t* e);
  static bool nameDone(void* ctx, const char* text);
  static void shareToggled(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
