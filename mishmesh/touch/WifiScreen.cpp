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

// Children of a network row, in the order addNetwork() creates them.
enum { ROW_SIGNAL, ROW_TEXT, ROW_LOCK };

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
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Wi-Fi", backClicked, this);
  _scan = headerAction(h, Icon::Refresh, scanClicked, this);
  _list = settingsList(scr);
  _switch = switchRow(_list, "Wi-Fi", _wifi != nullptr && _wifi->enabled(), switched, this);
  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  if (_wifi != nullptr && _wifi->enabled() && !_wifi->scanning()) _wifi->scan();
  fill();
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, 500, this);
  return scr;
}

static bool touching() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
  return false;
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
  lv_obj_add_event_cb(row, rowClicked, LV_EVENT_CLICKED, this);
  lv_obj_set_user_data(row, (void*)(intptr_t)i);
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
  fadeShow(_scan, on);
  setColor(lv_obj_get_child(_scan, 0), _wifi->scanning() ? Token::Accent : Token::Text);
  if (!on) return;

  groupGap(_list);
  int n = _wifi->networkCount();
  if (n == 0 && _wifi->scanning()) {
    lv_obj_t* spin = lv_spinner_create(_list);
    lv_obj_set_size(spin, 44, 44);
    lv_obj_set_style_arc_width(spin, 4, 0);
    lv_obj_set_style_arc_color(spin, theme::color(Token::Line), 0);
    lv_obj_set_style_arc_width(spin, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spin, theme::color(Token::Accent), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(spin, true, LV_PART_INDICATOR);
    lv_obj_set_style_margin_top(spin, theme::space(6), 0);
    return;
  }
  if (n == 0) {
    label(_list, Type::Small, Token::TextDim, "No networks found.");
    return;
  }
  for (int i = 0; i < n; i++) addNetwork(i);
}

void WifiScreen::switched(lv_event_t* e) {
  WifiScreen* self = (WifiScreen*)lv_event_get_user_data(e);
  if (self->_wifi == nullptr) return;
  bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  self->_wifi->setEnabled(on);
  if (on) self->_wifi->scan();
  self->fill();
}

void WifiScreen::scanClicked(lv_event_t* e) {
  WifiScreen* self = (WifiScreen*)lv_event_get_user_data(e);
  if (self->_wifi == nullptr) return;
  self->_wifi->scan();
  self->fill();
}

// The list rebuilds as scans come in, so the name is kept, not the row.
void WifiScreen::rowClicked(lv_event_t* e) {
  WifiScreen* self = (WifiScreen*)lv_event_get_user_data(e);
  int i = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (i >= self->_wifi->networkCount()) return;
  const WifiNetwork& n = self->_wifi->network(i);
  copyStr(self->_picked, sizeof(self->_picked), n.ssid);
  if (strcmp(n.ssid, self->_wifi->ssid()) == 0) {
    self->_nav->openSheet(CURRENT_ROWS, 1, savedPicked, self);
  } else if (n.saved) {
    self->_nav->openSheet(SAVED_ROWS, 2, savedPicked, self);
  } else if (!n.secure) {
    self->_wifi->join(n.ssid, "");
    self->fill();
  } else {
    self->_nav->openTextEntry(n.ssid, "", WifiService::PASSWORD_MAX, passwordDone, self);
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
void WifiScreen::tick(lv_timer_t* t) {
  WifiScreen* self = (WifiScreen*)lv_timer_get_user_data(t);
  if (self->_wifi != nullptr && self->_wifi->seq() != self->_builtSeq && !touching()) self->fill();
}

void WifiScreen::deleted(lv_event_t* e) {
  WifiScreen* self = (WifiScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void WifiScreen::backClicked(lv_event_t* e) { ((WifiScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
