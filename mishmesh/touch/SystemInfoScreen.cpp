#ifdef MISHMESH_TOUCH_UI

#include "SystemInfoScreen.h"
#include "Ui.h"
#include <stdint.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

namespace {
// Row user data: 1 keeps the identity.
bool keepFlag(lv_obj_t* row) { return lv_obj_get_user_data(row) != nullptr; }
}  // namespace

lv_obj_t* SystemInfoScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "System info", backClicked, this);
  lv_obj_t* list = settingsList(scr);

  SystemStats s;
  if (app != nullptr) app->systemStats(s);
  _lineCount = formatSystemStats(s, _text, SYSSTATS_MAX_LINES);
  for (int i = 0; i < _lineCount; i++) {
    _lines[i] = label(list, Type::Small, Token::Text, _text[i]);
    lv_obj_set_width(_lines[i], LV_PCT(100));
  }

  char key[65] = {};
  if (app != nullptr) app->selfPublicKeyHex(key, sizeof(key), 32);
  if (key[0]) {
    label(list, Type::Small, Token::TextDim, "Public key:");
    lv_obj_t* hex = label(list, Type::Caption, Token::Text, key);
    lv_obj_set_width(hex, LV_PCT(100));
    lv_label_set_long_mode(hex, LV_LABEL_LONG_MODE_WRAP);
  }

  groupGap(list);
  lv_obj_t* keep = settingsRow(list, "Factory reset (keep identity)", resetClicked, this);
  lv_obj_set_user_data(keep, (void*)(uintptr_t)1);
  setColor(lv_obj_get_child(keep, 0), Token::Danger);
  lv_obj_t* wipe = settingsRow(list, "Factory reset (full wipe)", resetClicked, this);
  setColor(lv_obj_get_child(wipe, 0), Token::Danger);

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, 1000, this);
  return scr;
}

void SystemInfoScreen::refresh() {
  if (_app == nullptr) return;
  SystemStats s;
  _app->systemStats(s);
  int n = formatSystemStats(s, _text, SYSSTATS_MAX_LINES);
  if (n > _lineCount) n = _lineCount;
  for (int i = 0; i < n; i++) setText(_lines[i], _text[i]);
}

void SystemInfoScreen::tick(lv_timer_t* t) { ((SystemInfoScreen*)lv_timer_get_user_data(t))->refresh(); }

void SystemInfoScreen::deleted(lv_event_t* e) {
  SystemInfoScreen* self = (SystemInfoScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  if (self->_tick != nullptr) lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void SystemInfoScreen::resetClicked(lv_event_t* e) {
  SystemInfoScreen* self = (SystemInfoScreen*)lv_event_get_user_data(e);
  bool keep = keepFlag((lv_obj_t*)lv_event_get_current_target(e));
  self->_keep = keep;
  self->_nav->confirm(keep ? "Reset, keep identity" : "Reset, full wipe",
                      keep ? "Erase data, keep identity. Can't undo." : "Erase all incl. identity. Can't undo.",
                      "Reset", resetConfirmed, self);
}

void SystemInfoScreen::resetConfirmed(void* ctx) {
  SystemInfoScreen* self = (SystemInfoScreen*)ctx;
  if (self->_app != nullptr) self->_app->factoryReset(self->_keep);
}

void SystemInfoScreen::backClicked(lv_event_t* e) {
  ((SystemInfoScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
