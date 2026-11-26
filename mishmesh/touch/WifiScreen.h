#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {

class WifiService;

namespace touch {

// The switch, then the networks in range: tap one to join it (asking for a
// password the first time) or to forget a saved one.
class WifiScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  WifiService* _wifi = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _switch = nullptr;
  lv_obj_t* _scan = nullptr;
  lv_timer_t* _tick = nullptr;
  uint32_t _builtSeq = 0;
  char _picked[33] = {0};

  void fill();
  void addNetwork(int i);

  static void switched(lv_event_t* e);
  static void scanClicked(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
  static void savedPicked(void* ctx, int row);
  static bool passwordDone(void* ctx, const char* text);
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
