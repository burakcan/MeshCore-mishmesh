#ifdef MISHMESH_TOUCH_UI

#include "SettingsScreen.h"
#include "Ui.h"
#include <stdint.h>

namespace mishmesh {
namespace touch {

using theme::Icon;

namespace {

struct Entry {
  SettingsSection section;
  const char* label;
  Icon icon;
  bool (*shown)(AppServices* app);
};

bool always(AppServices*) { return true; }
bool never(AppServices*) { return false; }
bool hasWifi(AppServices* app) { return app != nullptr && app->wifi() != nullptr; }

const Entry ENTRIES[] = {
  {SettingsSection::Home, "Home", Icon::Grid, always},
  {SettingsSection::Display, "Display", Icon::Sun, always},
  {SettingsSection::Battery, "Battery", Icon::BatteryFull, never},
  {SettingsSection::Contacts, "Contacts", Icon::Users, always},
  {SettingsSection::Messages, "Messages", Icon::Chat, always},
  {SettingsSection::Advert, "Advert", Icon::Radio, never},
  {SettingsSection::Radio, "Radio", Icon::Radio, never},
  {SettingsSection::Wifi, "Wi-Fi", Icon::Wifi, hasWifi},
  {SettingsSection::Time, "Time & date", Icon::Clock, always},
  {SettingsSection::Experimental, "Experimental", Icon::Cpu, never},
  {SettingsSection::SystemInfo, "System info", Icon::Info, never},
};

}  // namespace

lv_obj_t* SettingsScreen::build(AppServices* app, Nav* nav) {
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Settings", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  for (const Entry& e : ENTRIES) {
    if (!e.shown(app)) continue;
    lv_obj_t* row = settingsRow(list, e.label, rowClicked, this, true, (int)e.icon);
    lv_obj_set_user_data(row, (void*)(uintptr_t)e.section);
  }
  return scr;
}

void SettingsScreen::backClicked(lv_event_t* e) {
  ((SettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

void SettingsScreen::rowClicked(lv_event_t* e) {
  SettingsScreen* self = (SettingsScreen*)lv_event_get_user_data(e);
  lv_obj_t* row = (lv_obj_t*)lv_event_get_current_target(e);
  self->_nav->openSettingsSection((SettingsSection)(uintptr_t)lv_obj_get_user_data(row));
}

}  // namespace touch
}  // namespace mishmesh

#endif
