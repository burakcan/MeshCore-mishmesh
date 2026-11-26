#ifdef MISHMESH_TOUCH_UI

#include "HomeSettingsScreen.h"
#include "Ui.h"
#include <stdint.h>
#include <stdio.h>

namespace mishmesh {
namespace touch {

lv_obj_t* HomeSettingsScreen::build(Nav* nav, AppsScreen::AvailableFn available) {
  _nav = nav;
  _available = available;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Home", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  static const char* const NAMES[UiPrefs::TOUCH_SHORTCUTS] = {"Shortcut 1", "Shortcut 2", "Shortcut 3"};
  for (int i = 0; i < UiPrefs::TOUCH_SHORTCUTS; i++) {
    lv_obj_t* row = settingsRow(list, NAMES[i], rowClicked, this, true);
    lv_obj_set_user_data(row, (void*)(uintptr_t)i);
    _values[i] = rowValue(row);
    setValue(i);
  }
  return scr;
}

void HomeSettingsScreen::setValue(int slot) {
  int app = uiPrefs().touchShortcut(slot);
  setText(_values[slot], app == UiPrefs::SHORTCUT_NONE ? "None" : AppsScreen::appLabel((AppsScreen::App)app));
}

void HomeSettingsScreen::rowClicked(lv_event_t* e) {
  HomeSettingsScreen* self = (HomeSettingsScreen*)lv_event_get_user_data(e);
  self->_slot = (int)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  int current = uiPrefs().touchShortcut(self->_slot);
  int checked = 0;
  self->_rows[0] = "None";
  self->_apps[0] = UiPrefs::SHORTCUT_NONE;
  int n = 1;
  for (int a = 0; a < UiPrefs::TOUCH_APP_COUNT; a++) {
    if (!self->_available((AppsScreen::App)a)) continue;
    self->_rows[n] = AppsScreen::appLabel((AppsScreen::App)a);
    self->_apps[n] = a;
    if (a == current) checked = n;
    n++;
  }
  self->_rowCount = n;
  self->_nav->openSheet(self->_rows, n, picked, self, checked);
}

void HomeSettingsScreen::picked(void* ctx, int row) {
  HomeSettingsScreen* self = (HomeSettingsScreen*)ctx;
  if (row < 0 || row >= self->_rowCount) return;
  uiPrefs().setTouchShortcut(self->_slot, self->_apps[row]);
  self->setValue(self->_slot);
}

void HomeSettingsScreen::backClicked(lv_event_t* e) {
  ((HomeSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
