#ifdef MISHMESH_TOUCH_UI

#include "AdvertSettingsScreen.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

// NodePrefs::node_name is char[32]; one byte goes to the terminator.
static const int NAME_MAX_BYTES = 31;

lv_obj_t* AdvertSettingsScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Advert", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  _nameValue = rowValue(settingsRow(list, "Device name", nameClicked, this, true));
  setText(_nameValue, app != nullptr ? app->nodeName() : "");
  groupGap(list);
  switchRow(list, "Share position", app != nullptr && app->shareLocationInAdvert(), shareToggled, this);
  return scr;
}

void AdvertSettingsScreen::nameClicked(lv_event_t* e) {
  AdvertSettingsScreen* self = (AdvertSettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  self->_nav->openTextEntry("Device name", self->_app->nodeName(), NAME_MAX_BYTES, nameDone, self);
}

bool AdvertSettingsScreen::nameDone(void* ctx, const char* text) {
  AdvertSettingsScreen* self = (AdvertSettingsScreen*)ctx;
  if (!self->_app->setNodeName(text)) return false;
  setText(self->_nameValue, self->_app->nodeName());
  return true;
}

void AdvertSettingsScreen::shareToggled(lv_event_t* e) {
  AdvertSettingsScreen* self = (AdvertSettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  self->_app->setShareLocationInAdvert(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}

void AdvertSettingsScreen::backClicked(lv_event_t* e) {
  ((AdvertSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
