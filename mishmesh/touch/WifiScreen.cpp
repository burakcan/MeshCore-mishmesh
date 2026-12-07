#ifdef MISHMESH_TOUCH_UI

#include "WifiScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/Wifi.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const char* const CURRENT_ROWS[] = {"Forget"};
static const char* const SAVED_ROWS[] = {"Connect", "Forget"};

static Icon signalIcon(int8_t rssi) {
  if (rssi >= -60) return Icon::Wifi;
  if (rssi >= -70) return Icon::WifiHigh;
  if (rssi >= -80) return Icon::WifiLow;
  return Icon::WifiZero;
}

lv_obj_t* WifiScreen::build(AppServices* app, Nav* nav) {
  _wifi = app != nullptr ? app->wifi() : nullptr;
  lv_obj_t* scr = open(nav, "Wi-Fi");
  _scan = action(Icon::Refresh, Scan);
  _list = settingsList(scr);
  _switch = toggle(_list, "Wi-Fi", Switch, _wifi != nullptr && _wifi->enabled());
  if (_wifi != nullptr && _wifi->enabled() && !_wifi->scanning()) _wifi->scan();
  fill();
  watch(500);
  return scr;
}

void WifiScreen::addNetwork(int i) {
  const WifiNetwork& n = _wifi->network(i);
  bool current = strcmp(n.ssid, _wifi->ssid()) == 0;
  char caption[40] = "";
  if (current && _wifi->online()) {
    char ip[16];
    _wifi->address(ip, sizeof(ip));
    snprintf(caption, sizeof(caption), "Connected - %s", ip);
  } else if (current) {
    snprintf(caption, sizeof(caption), "Connecting");
  } else if (n.failed) {
    snprintf(caption, sizeof(caption), "Couldn't connect");
  } else if (n.saved) {
    snprintf(caption, sizeof(caption), "Saved");
  }

  lv_obj_t* row = listRow(_list);
  lv_obj_set_size(row, LV_PCT(100), theme::ROW_H);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  onTap(row, i);
  iconLabel(row, signalIcon(n.rssi), 18, current ? Token::Accent : Token::Text);
  lv_obj_t* text = box(row);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  oneLine(label(text, Type::Body, Token::Text, n.ssid));
  if (caption[0]) oneLine(label(text, Type::Caption, n.failed ? Token::Danger : Token::TextDim, caption));
  if (n.secure) iconLabel(row, Icon::Lock, 14, Token::TextDim);
}

// Everything under the switch is rebuilt; the switch stays so its animation
// is not cut short.
void WifiScreen::fill() {
  if (_wifi == nullptr) return;
  _builtSeq = _wifi->seq();
  while (lv_obj_get_child_count(_list) > 1) lv_obj_delete(lv_obj_get_child(_list, 1));
  bool on = _wifi->enabled();
  if (on != lv_obj_has_state(_switch, LV_STATE_CHECKED)) {
    if (on) lv_obj_add_state(_switch, LV_STATE_CHECKED);
    else lv_obj_remove_state(_switch, LV_STATE_CHECKED);
  }
  loading(false);
  fadeShow(_scan, on);
  setColor(lv_obj_get_child(_scan, 0), _wifi->scanning() ? Token::Accent : Token::Text);
  if (!on) return;

  groupGap(_list);
  int n = _wifi->networkCount();
  if (n == 0 && _wifi->scanning()) {
    loading(true);
    return;
  }
  if (n == 0) {
    label(_list, Type::Small, Token::TextDim, "No networks found.");
    return;
  }
  for (int i = 0; i < n; i++) addNetwork(i);
}

void WifiScreen::tapped(int id) {
  if (_wifi == nullptr) return;
  if (id >= 0) {
    pick(id);
    return;
  }
  bool on = lv_obj_has_state(_switch, LV_STATE_CHECKED);
  if (id == Switch) _wifi->setEnabled(on);
  if (on) _wifi->scan();
  fill();
}

// The list rebuilds as scans come in, so the name is kept, not the row.
void WifiScreen::pick(int i) {
  if (i >= _wifi->networkCount()) return;
  const WifiNetwork& n = _wifi->network(i);
  copyStr(_picked, sizeof(_picked), n.ssid);
  if (strcmp(n.ssid, _wifi->ssid()) == 0) {
    _nav->openSheet(CURRENT_ROWS, 1, savedPicked, this);
  } else if (n.saved) {
    _nav->openSheet(SAVED_ROWS, 2, savedPicked, this);
  } else if (!n.secure) {
    _wifi->join(n.ssid, "");
    fill();
  } else {
    _nav->openTextEntry(n.ssid, "", WifiService::PASSWORD_MAX, passwordDone, this);
  }
}

void WifiScreen::savedPicked(void* ctx, int row) {
  WifiScreen* self = (WifiScreen*)ctx;
  if (self->_screen == nullptr) return;
  bool current = strcmp(self->_picked, self->_wifi->ssid()) == 0;
  // The current network's sheet has only Forget.
  if (!current && row == 0) self->_wifi->joinSaved(self->_picked);
  else self->_wifi->forget(self->_picked);
  self->fill();
}

bool WifiScreen::passwordDone(void* ctx, const char* text) {
  WifiScreen* self = (WifiScreen*)ctx;
  if (text == nullptr || text[0] == '\0') return false;
  self->_wifi->join(self->_picked, text);
  return true;
}

// Rebuilt only when something changed, and never under a finger: deleting
// the rows would cancel a drag.
void WifiScreen::tick() {
  if (_wifi != nullptr && _wifi->seq() != _builtSeq && !touching()) fill();
}

}  // namespace touch
}  // namespace mishmesh

#endif
