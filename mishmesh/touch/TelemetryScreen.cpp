#ifdef MISHMESH_TOUCH_UI

#include "TelemetryScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/TelemetryDecode.h>

namespace mishmesh {
namespace touch {

static const uint32_t TIMEOUT_MS = 12000;   // as mono

lv_obj_t* TelemetryScreen::build(ContactsService* svc, Nav* nav, const uint8_t* key, const char* name) {
  _svc = svc;
  memcpy(_key, key, PUBKEY_LEN);
  lv_obj_t* scr = open(nav, name);
  action(theme::Icon::Refresh, 0);
  _list = settingsList(scr);
  _empty = emptyState(scr, theme::Icon::Thermometer, "");
  request();
  return scr;
}

void TelemetryScreen::request() {
  if (_svc == nullptr) return;
  _seq = _svc->telemetrySeq();
  _askedAt = lv_tick_get();
  if (!_svc->requestTelemetry(_key)) {
    finish("Request not sent");
    return;
  }
  setEmptyText(_empty, "");
  loading(true);
  watch(200);
}

void TelemetryScreen::finish(const char* message) {
  unwatch();
  loading(false);
  // Readings from before a refresh stay up.
  if (message[0] != '\0' && lv_obj_get_child_count(_list) > 0) _nav->toast(message);
  else setEmptyText(_empty, message);
}

void TelemetryScreen::show(const TelemetryView& v) {
  lv_obj_clean(_list);
  char value[40];
  for (int i = 0; i < v.count; i++) {
    lv_obj_t* r = settingsRow(_list, telemTypeName(v.fields[i].type), nullptr, nullptr);
    lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
    formatField(v.fields[i], value, sizeof(value));
    setText(rowValue(r), value);
  }
}

void TelemetryScreen::tick() {
  TelemetryView v;
  if (_svc->telemetrySeq() != _seq && _svc->latestTelemetry(_key, v)) {
    bool any = v.valid && v.count > 0;
    if (any) show(v);
    finish(any ? "" : "It sent no readings");
  } else if (lv_tick_elaps(_askedAt) > TIMEOUT_MS) {
    finish("No reply");
  }
}

void TelemetryScreen::tapped(int id) {
  (void)id;
  request();
}

}  // namespace touch
}  // namespace mishmesh

#endif
