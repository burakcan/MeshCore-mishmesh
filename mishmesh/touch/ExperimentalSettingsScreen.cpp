#ifdef MISHMESH_TOUCH_UI

#include "ExperimentalSettingsScreen.h"
#include "Ui.h"
#include <mishmesh/applets/settings/SettingsText.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

lv_obj_t* ExperimentalSettingsScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Experimental", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  _hashValue = rowValue(settingsRow(list, "Path hash size", hashClicked, this, true));
  setText(_hashValue, pathHashLabel(app != nullptr ? app->pathHashMode() : 0));
  lv_obj_t* info = label(list, Type::Caption, Token::TextDim, PATH_HASH_INFO);
  lv_obj_set_width(info, LV_PCT(100));
  lv_obj_set_style_pad_hor(info, theme::space(2), 0);
  return scr;
}

void ExperimentalSettingsScreen::hashClicked(lv_event_t* e) {
  ExperimentalSettingsScreen* self = (ExperimentalSettingsScreen*)lv_event_get_user_data(e);
  if (self->_app == nullptr) return;
  for (int i = 0; i < 3; i++) self->_rows[i] = pathHashLabel((uint8_t)i);
  int cur = self->_app->pathHashMode();
  self->_nav->openSheet(self->_rows, 3, hashPicked, self, cur >= 0 && cur < 3 ? cur : 0);
}

void ExperimentalSettingsScreen::hashPicked(void* ctx, int row) {
  ExperimentalSettingsScreen* self = (ExperimentalSettingsScreen*)ctx;
  if (row < 0 || row > 2) return;
  self->_app->setPathHashMode((uint8_t)row);
  setText(self->_hashValue, pathHashLabel((uint8_t)row));
}

void ExperimentalSettingsScreen::backClicked(lv_event_t* e) {
  ((ExperimentalSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
