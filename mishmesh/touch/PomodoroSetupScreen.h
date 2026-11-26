#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Mono's Pomodoro setup as a list: the four lengths (each on a wheel) and
// Auto-advance.
class PomodoroSetupScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  Nav* _nav = nullptr;
  lv_obj_t* _list = nullptr;
  int _field = -1;   // the setting a wheel was opened for

  void fill();

  static void fieldClicked(lv_event_t* e);
  static void picked(void* ctx, const int16_t* v);
  static void autoSwitched(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
