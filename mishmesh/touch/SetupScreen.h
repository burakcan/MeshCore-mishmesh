#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/applets/settings/SetupDraft.h>

namespace mishmesh {
namespace touch {

// First-boot setup, a step at a time. It cannot be left early: Back goes to
// the step before.
class SetupScreen : private LiveScreen {
public:
  void begin(AppServices* app);
  lv_obj_t* build(Nav* nav);
  void previous();

private:
  enum Step : uint8_t { Welcome, Name, Region, Time, Done, STEP_COUNT };
  enum Tap { Next = 100, EditName, Zone, AutoSync, Gps };   // above the presets' rows

  AppServices* _app = nullptr;
  SetupDraft _draft;
  int _step = Welcome;
  lv_obj_t* _body = nullptr;

  void show();
  void message(theme::Icon icon, const char* title, const char* text);
  void tapped(int id) override;
  static bool nameDone(void* ctx, const char* text);
  static bool zoneMarked(void* ctx, int city);
  static void zonePicked(void* ctx, int city);
};

}  // namespace touch
}  // namespace mishmesh

#endif
