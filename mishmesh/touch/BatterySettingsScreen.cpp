#ifdef MISHMESH_TOUCH_UI

#include "BatterySettingsScreen.h"
#include "Ui.h"
#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/UiPrefs.h>
#include <stdint.h>
#include <stdio.h>

namespace mishmesh {
namespace touch {

lv_obj_t* BatterySettingsScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  _nav = nav;
  _previewed = false;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Battery", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  for (int i = 0; i < 3; i++) _modeRows[i] = battModeLabel(i);
  _modeValue = rowValue(settingsRow(list, "Indicator", modeClicked, this, true));
  setText(_modeValue, battModeLabel((int)uiPrefs().battMode()));
  groupGap(list);
  int cal = app != nullptr ? app->batteryCalPercent() : 100;
  lv_obj_t* slider = sliderRow(list, "Calibration", 50, 150, cal, calChanged, this);
  _calLabel = lv_obj_get_child(lv_obj_get_parent(slider), 0);
  showCal(cal);
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  return scr;
}

void BatterySettingsScreen::showCal(int pct) {
  char val[24];
  char buf[40];
  battCalLabel(val, sizeof(val), pct, _app != nullptr ? _app->batteryMillivoltsLive() : 0);
  snprintf(buf, sizeof(buf), "Calibration\n%s", val);
  setText(_calLabel, buf);
}

void BatterySettingsScreen::modeClicked(lv_event_t* e) {
  BatterySettingsScreen* self = (BatterySettingsScreen*)lv_event_get_user_data(e);
  self->_nav->openSheet(self->_modeRows, 3, modePicked, self, (int)uiPrefs().battMode());
}

void BatterySettingsScreen::modePicked(void* ctx, int row) {
  BatterySettingsScreen* self = (BatterySettingsScreen*)ctx;
  if (row < 0 || row > 2) return;
  uiPrefs().setBattMode((UiPrefs::BattMode)row);
  setText(self->_modeValue, battModeLabel(row));
}

void BatterySettingsScreen::calChanged(lv_event_t* e) {
  BatterySettingsScreen* self = (BatterySettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  int v = lv_slider_get_value((lv_obj_t*)lv_event_get_target(e));
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    self->_app->previewBatteryCalibration(v);
    self->_previewed = true;
    self->showCal(v);
    return;
  }
  if (v != self->_app->batteryCalPercent()) self->_app->setBatteryCalibration(v);
  self->_previewed = false;
  self->showCal(v);
}

// Leaving mid-drag would otherwise keep the preview applied but unsaved.
void BatterySettingsScreen::deleted(lv_event_t* e) {
  BatterySettingsScreen* self = (BatterySettingsScreen*)lv_event_get_user_data(e);
  if (self->_previewed && self->_app != nullptr) self->_app->previewBatteryCalibration(self->_app->batteryCalPercent());
  self->_previewed = false;
}

void BatterySettingsScreen::backClicked(lv_event_t* e) {
  ((BatterySettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
