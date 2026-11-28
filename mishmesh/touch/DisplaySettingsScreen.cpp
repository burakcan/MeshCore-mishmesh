#ifdef MISHMESH_TOUCH_UI

#include "DisplaySettingsScreen.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <mishmesh/core/UiPrefs.h>
#include <stdint.h>

namespace mishmesh {
namespace touch {

#ifdef MISHMESH_TOUCH_ROTATION
// Indexed by the UiPrefs rotation choice.
static const char* const ORIENT_NAMES[] = {"Landscape", "Portrait"};
static const int ORIENT_COUNT = 2;
#endif

lv_obj_t* DisplaySettingsScreen::build(AppServices* app, DisplayDriver* panel, Nav* nav) {
  _app = app;
  _panel = panel;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Display", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  sliderRow(list, "Brightness", UiPrefs::BACKLIGHT_MIN, 255, uiPrefs().backlight(), brightnessChanged, this);
  groupGap(list);
  for (int i = 0; i < SCREEN_SLEEP_COUNT; i++) _sleepRows[i] = screenSleepLabel(i);
  for (int i = 0; i < WAKE_HOME_COUNT; i++) _homeRows[i] = wakeHomeLabel(i);
  if (app != nullptr) {
    _sleepValue = rowValue(settingsRow(list, "Screen sleep", sleepClicked, this, true));
    setText(_sleepValue, screenSleepLabel(app->screenSleepIndex()));
    _homeValue = rowValue(settingsRow(list, "Return to home", homeClicked, this, true));
    setText(_homeValue, wakeHomeLabel(app->wakeHomeIndex()));
  }
  groupGap(list);
#ifdef MISHMESH_TOUCH_ROTATION
  _orientValue = rowValue(settingsRow(list, "Orientation", orientClicked, this, true));
  showOrientation();
#endif
  setText(rowValue(settingsRow(list, "Wallpaper", wallpaperClicked, this, true)),
          wallpaperName(wallpaper().choice()));
  switchRow(list, "Dark mode", uiPrefs().darkMode(), darkToggled, this);
  switchRow(list, "Lock screen", uiPrefs().lockScreen(), lockToggled, this);
  return scr;
}

void DisplaySettingsScreen::brightnessChanged(lv_event_t* e) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)lv_event_get_user_data(e);
  int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    if (self->_panel != nullptr) self->_panel->setBrightness((uint8_t)v);
    return;
  }
  uiPrefs().setBacklight(v);
}

void DisplaySettingsScreen::sleepClicked(lv_event_t* e) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  self->_nav->openSheet(self->_sleepRows, SCREEN_SLEEP_COUNT, sleepPicked, self, self->_app->screenSleepIndex());
}

void DisplaySettingsScreen::homeClicked(lv_event_t* e) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  self->_nav->openSheet(self->_homeRows, WAKE_HOME_COUNT, homePicked, self, self->_app->wakeHomeIndex());
}

void DisplaySettingsScreen::sleepPicked(void* ctx, int row) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)ctx;
  if (row < 0 || row >= SCREEN_SLEEP_COUNT) return;
  self->_app->setScreenSleepIndex((uint8_t)row);
  setText(self->_sleepValue, screenSleepLabel(row));
}

void DisplaySettingsScreen::homePicked(void* ctx, int row) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)ctx;
  if (row < 0 || row >= WAKE_HOME_COUNT) return;
  self->_app->setWakeHomeIndex((uint8_t)row);
  setText(self->_homeValue, wakeHomeLabel(row));
}

#ifdef MISHMESH_TOUCH_ROTATION
void DisplaySettingsScreen::showOrientation() {
  if (_orientValue != nullptr) setText(_orientValue, ORIENT_NAMES[uiPrefs().rotation() & 1]);
}

void DisplaySettingsScreen::orientClicked(lv_event_t* e) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)lv_event_get_user_data(e);
  self->_nav->openSheet(ORIENT_NAMES, ORIENT_COUNT, orientPicked, self, uiPrefs().rotation() & 1);
}

void DisplaySettingsScreen::orientPicked(void* ctx, int row) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)ctx;
  if (row < 0 || row >= ORIENT_COUNT) return;
  self->_nav->setRotation(row);
  self->showOrientation();
}
#endif

void DisplaySettingsScreen::darkToggled(lv_event_t* e) {
  DisplaySettingsScreen* self = (DisplaySettingsScreen*)lv_event_get_user_data(e);
  uiPrefs().setDarkMode(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
  self->_nav->applyTheme();
}

void DisplaySettingsScreen::wallpaperClicked(lv_event_t* e) {
  ((DisplaySettingsScreen*)lv_event_get_user_data(e))->_nav->openWallpaper();
}

void DisplaySettingsScreen::lockToggled(lv_event_t* e) {
  uiPrefs().setLockScreen(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}

void DisplaySettingsScreen::backClicked(lv_event_t* e) {
  ((DisplaySettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
