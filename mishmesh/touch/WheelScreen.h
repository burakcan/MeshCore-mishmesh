#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Picks a few numbers at once on spinning wheels: a timer's h/min/sec, an
// alarm time, a date. Done reports every column; Back drops the change.
class WheelScreen {
public:
  static const int MAX_COLUMNS = 5;

  lv_obj_t* build(Nav* nav, const char* title, const Nav::WheelColumn* cols, int n, Nav::WheelFn done,
                  void* ctx);

private:
  // A year column (76 entries of "2026") is the longest.
  static const int OPTIONS_MAX = 400;

  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  Nav::WheelFn _done = nullptr;
  void* _ctx = nullptr;
  int _n = 0;
  Nav::WheelColumn _cols[MAX_COLUMNS];
  lv_obj_t* _wheels[MAX_COLUMNS] = {};
  char _options[MAX_COLUMNS][OPTIONS_MAX];

  void sizeWheels();

  static void screenTurned(lv_event_t* e);
  static void doneClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
