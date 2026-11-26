#ifdef MISHMESH_TOUCH_UI

#include "TelemetryScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/TelemetryDecode.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const uint32_t TIMEOUT_MS = 12000;   // as mono

lv_obj_t* TelemetryScreen::build(ContactsService* svc, Nav* nav, const uint8_t* key, const char* name) {
  _svc = svc;
  _nav = nav;
  memcpy(_key, key, PUBKEY_LEN);
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, name, backClicked, this);
  headerAction(h, theme::Icon::Activity, againClicked, this);
  _list = settingsList(scr);
  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // A screen still sliding out shares this instance; its timer goes first.
  if (_poll != nullptr) lv_timer_delete(_poll);
  _poll = nullptr;
  request();
  return scr;
}

void TelemetryScreen::request() {
  if (_svc == nullptr) return;
  lv_obj_clean(_list);
  _status = label(_list, Type::Body, Token::TextDim, "Asking...");
  lv_obj_set_style_pad_top(_status, theme::space(5), 0);
  if (!_svc->requestTelemetry(_key)) {
    setText(_status, "Request not sent");
    return;
  }
  _seq = _svc->telemetrySeq();
  _askedAt = lv_tick_get();
  if (_poll == nullptr) _poll = lv_timer_create(pollTick, 200, this);
}

void TelemetryScreen::show(const TelemetryView& v) {
  lv_obj_clean(_list);
  if (!v.valid || v.count == 0) {
    label(_list, Type::Body, Token::TextDim, "Replied with no readings");
    return;
  }
  char value[40];
  for (int i = 0; i < v.count; i++) {
    lv_obj_t* r = settingsRow(_list, telemTypeName(v.fields[i].type), nullptr, nullptr);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
    formatField(v.fields[i], value, sizeof(value));
    setText(rowValue(r), value);
  }
}

void TelemetryScreen::pollTick(lv_timer_t* t) {
  TelemetryScreen* self = (TelemetryScreen*)lv_timer_get_user_data(t);
  TelemetryView v;
  if (self->_svc->telemetrySeq() != self->_seq && self->_svc->latestTelemetry(self->_key, v)) {
    self->show(v);
  } else if (lv_tick_elaps(self->_askedAt) > TIMEOUT_MS) {
    setText(self->_status, "No reply");
  } else {
    return;
  }
  lv_timer_delete(t);
  self->_poll = nullptr;
}

void TelemetryScreen::deleted(lv_event_t* e) {
  TelemetryScreen* self = (TelemetryScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  if (self->_poll != nullptr) lv_timer_delete(self->_poll);
  self->_poll = nullptr;
  self->_screen = nullptr;
}

void TelemetryScreen::backClicked(lv_event_t* e) { ((TelemetryScreen*)lv_event_get_user_data(e))->_nav->back(); }
void TelemetryScreen::againClicked(lv_event_t* e) { ((TelemetryScreen*)lv_event_get_user_data(e))->request(); }

}  // namespace touch
}  // namespace mishmesh

#endif
