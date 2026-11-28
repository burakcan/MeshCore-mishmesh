#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ScreenSleep.h>
#include <mishmesh/core/WakeHome.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Brightness, sleep, return-to-home, wallpaper, theme and lock. Brightness and the theme
// are also in the drawer, which reads the same prefs.
class DisplaySettingsScreen {
public:
  lv_obj_t* build(AppServices* app, DisplayDriver* panel, Nav* nav);
#ifdef MISHMESH_TOUCH_ROTATION
  // The saved choice, after the shell had to put it back.
  void showOrientation();
#endif

private:
  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  DisplayDriver* _panel = nullptr;
  lv_obj_t* _sleepValue = nullptr;
  lv_obj_t* _homeValue = nullptr;
  const char* _sleepRows[SCREEN_SLEEP_COUNT] = {};
  const char* _homeRows[WAKE_HOME_COUNT] = {};
#ifdef MISHMESH_TOUCH_ROTATION
  lv_obj_t* _orientValue = nullptr;
  static void orientClicked(lv_event_t* e);
  static void orientPicked(void* ctx, int row);
#endif

  static void brightnessChanged(lv_event_t* e);
  static void sleepClicked(lv_event_t* e);
  static void homeClicked(lv_event_t* e);
  static void sleepPicked(void* ctx, int row);
  static void homePicked(void* ctx, int row);
  static void wallpaperClicked(lv_event_t* e);
  static void darkToggled(lv_event_t* e);
  static void lockToggled(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
