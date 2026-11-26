#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Live device stats, the node's public key and the two factory resets.
class SystemInfoScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_timer_t* _tick = nullptr;
  lv_obj_t* _lines[SYSSTATS_MAX_LINES] = {};
  int _lineCount = 0;
  bool _keep = false;
  char _text[SYSSTATS_MAX_LINES][SYSSTATS_LINE_LEN];

  void refresh();
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void resetClicked(lv_event_t* e);
  static void resetConfirmed(void* ctx);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
