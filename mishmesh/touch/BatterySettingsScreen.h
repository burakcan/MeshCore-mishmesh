#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Status bar battery style and the ADC calibration trim.
class BatterySettingsScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _modeValue = nullptr;
  lv_obj_t* _calLabel = nullptr;
  const char* _modeRows[3] = {};
  bool _previewed = false;

  void showCal(int pct);
  static void modeClicked(lv_event_t* e);
  static void modePicked(void* ctx, int row);
  static void calChanged(lv_event_t* e);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
