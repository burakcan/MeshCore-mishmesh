#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "Theme.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Base of the screens that watch something while they are up: a reply from
// another node, a scan, live numbers. It owns the header with its back
// button, one timer, and the rows' taps, reported by id.
//
// Screens are single long-lived objects, so the LVGL screen of an earlier
// visit can still be sliding out when the next one is built.
class LiveScreen {
public:
  virtual ~LiveScreen() {}

protected:
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;   // null once it is gone
  lv_obj_t* _header = nullptr;

  lv_obj_t* open(Nav* nav, const char* title);
  // Calls tick() every periodMs until unwatch() or the screen goes.
  void watch(uint32_t periodMs);
  void unwatch();
  virtual void tick() {}
  virtual void tapped(int id) { (void)id; }
  virtual void closed() {}

  // tapped(id) on a click.
  void onTap(lv_obj_t* obj, int id);
  lv_obj_t* row(lv_obj_t* list, const char* text, int id, bool drill = false, int lead = -1);
  lv_obj_t* toggle(lv_obj_t* list, const char* text, int id, bool on);
  lv_obj_t* action(theme::Icon icon, int id);
  // A spinner over the screen until told otherwise.
  void loading(bool on);
  // A finger is on the glass: rebuilding a list now would cancel its drag.
  static bool touching();

private:
  lv_timer_t* _timer = nullptr;
  lv_obj_t* _spinner = nullptr;

  static void timerFired(lv_timer_t* t);
  static void clicked(lv_event_t* e);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
