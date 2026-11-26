#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The app launcher: every app as a tile, in the mono app menu's order. Apps
// the touch UI does not have yet are shown dimmed and do nothing.
class AppsScreen {
public:
  enum class App : uint8_t { Messages, Contacts, Advert, Clock, Airtime, Game2048, Settings, About };
  typedef void (*OpenFn)(void* ctx, App app);
  typedef bool (*AvailableFn)(App app);
  typedef void (*BackFn)(void* ctx);

  static const char* appLabel(App a);
  static theme::Icon appIcon(App a);

  lv_obj_t* build(AvailableFn available, OpenFn onOpen, BackFn onBack, void* ctx);

private:
  OpenFn _onOpen = nullptr;
  BackFn _onBack = nullptr;
  void* _ctx = nullptr;

  static void tileClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void unreadChanged(lv_observer_t* o, lv_subject_t* s);
};

}  // namespace touch
}  // namespace mishmesh

#endif
