#ifdef MISHMESH_TOUCH_UI

#include "DiscoverScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

// Repeaters and sensors answer a node discover (ADV_TYPE bits, as mono).
static const uint8_t SCAN_TYPES = (1 << (uint8_t)ContactKind::Repeater) | (1 << (uint8_t)ContactKind::Sensor);
static const char* const ADD[] = {"Add to contacts"};

lv_obj_t* DiscoverScreen::build(ContactsService* svc, AppServices* app, Nav* nav) {
  _svc = svc;
  _app = app;
  _nav = nav;
  _builtSeq = 0;
  _builtHeard = -1;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Discover", backClicked, this);
  _scan = headerAction(h, theme::Icon::Radar, scanClicked, this);
  _list = settingsList(scr);
  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  fill();
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, 1000, this);
  return scr;
}

static bool touching() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
  return false;
}

const char* DiscoverScreen::nameFor(const uint8_t* key) const {
  ContactView v;
  for (int i = 0, n = _svc->countDiscovered(); i < n; i++)
    if (_svc->getDiscovered(i, v) && v.pubKey && memcmp(v.pubKey, key, 6) == 0) return v.name;
  for (int i = 0, n = _svc->contactCount(); i < n; i++)
    if (_svc->contactAt(i, v) && v.pubKey && memcmp(v.pubKey, key, 6) == 0) return v.name;
  return nullptr;
}

void DiscoverScreen::addRow(const char* title, const char* detail, const uint8_t* key, int& n) {
  if (n >= MAX_ROWS) return;
  lv_obj_t* r = settingsRow(_list, title, rowClicked, this);
  setText(rowValue(r), detail);
  memcpy(_keys[n], key, PUBKEY_LEN);
  lv_obj_set_user_data(r, (void*)(intptr_t)n);
  n++;
}

void DiscoverScreen::fill() {
  if (_svc == nullptr) return;
  _builtSeq = _svc->discoverSeq();
  _builtHeard = _svc->countDiscovered();
  _builtScanning = _svc->discoverScanning();
  lv_obj_clean(_list);
  int n = 0;
  char title[48], detail[32];

  // A running scan replaces the list until its replies are in.
  setColor(lv_obj_get_child(_scan, 0), _builtScanning ? Token::Accent : Token::Text);
  if (_builtScanning) {
    lv_obj_t* spin = lv_spinner_create(_list);
    lv_obj_set_size(spin, 44, 44);
    lv_obj_set_style_arc_width(spin, 4, 0);
    lv_obj_set_style_arc_color(spin, theme::color(Token::Line), 0);
    lv_obj_set_style_arc_width(spin, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spin, theme::color(Token::Accent), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(spin, true, LV_PART_INDICATOR);
    lv_obj_add_flag(spin, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_center(spin);
    return;
  }
  int found = _svc->discoverResultCount();
  for (int i = 0; i < found; i++) {
    ContactsService::DiscoverResultView r;
    if (!_svc->getDiscoverResult(i, r) || r.pubKey == nullptr) continue;
    // A reply carries no name; use the one its advert gave, if heard.
    const char* name = nameFor(r.pubKey);
    if (name != nullptr) snprintf(title, sizeof(title), "%s", name);
    else snprintf(title, sizeof(title), "%s %02X%02X%02X", contactTypeName(r.type), r.pubKey[0], r.pubKey[1], r.pubKey[2]);
    snprintf(detail, sizeof(detail), "%sSNR %.1f", _svc->isContact(r.pubKey) ? "added - " : "", r.snrX4 / 4.0);
    addRow(title, detail, r.pubKey, n);
  }

  if (n > 0) groupGap(_list);
  uint32_t now = _app ? _app->epochSeconds() : 0;
  int heard = 0;
  for (int i = 0; i < _builtHeard; i++) {
    ContactView v;
    if (!_svc->getDiscovered(i, v) || v.pubKey == nullptr) continue;
    uint32_t at = v.heardAt ? v.heardAt : v.lastAdvert;
    char age[12] = "";
    if (now && at && at <= now) contactFormatAge(now - at, age, sizeof(age));
    char hops[12];
    if (!v.hasPath) snprintf(hops, sizeof(hops), "flood");
    else if (v.hops == 0) snprintf(hops, sizeof(hops), "direct");
    else snprintf(hops, sizeof(hops), "%u hop%s", (unsigned)v.hops, v.hops == 1 ? "" : "s");
    if (age[0]) snprintf(detail, sizeof(detail), "%s - %s - %s ago", contactTypeName(v.type), hops, age);
    else snprintf(detail, sizeof(detail), "%s - %s", contactTypeName(v.type), hops);
    addRow(v.name, detail, v.pubKey, n);
    heard++;
  }
  if (heard == 0) label(_list, Type::Small, Token::TextDim, "Nothing new heard yet.");
}

void DiscoverScreen::scanClicked(lv_event_t* e) {
  DiscoverScreen* self = (DiscoverScreen*)lv_event_get_user_data(e);
  if (!self->_svc->startNodeDiscover(SCAN_TYPES)) {
    self->_nav->alert("Scan not sent", "Try again in a moment.");
    return;
  }
  self->fill();
}

void DiscoverScreen::rowClicked(lv_event_t* e) {
  DiscoverScreen* self = (DiscoverScreen*)lv_event_get_user_data(e);
  int i = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  // The list rebuilds as replies arrive, so keep the key, not the row.
  memcpy(self->_pickedKey, self->_keys[i], PUBKEY_LEN);
  if (self->_svc->isContact(self->_pickedKey)) {
    self->_nav->openContact(self->_pickedKey);
    return;
  }
  self->_nav->openSheet(ADD, 1, addPicked, self);
}

void DiscoverScreen::addPicked(void* ctx, int row) {
  (void)row;
  DiscoverScreen* self = (DiscoverScreen*)ctx;
  if (self->_screen == nullptr) return;
  if (!self->_svc->addDiscovered(self->_pickedKey)) {
    self->_nav->alert("Not added", "The contact list may be full.");
    return;
  }
  self->_nav->changed();
  self->fill();
}

// Rebuilt only when something changed, and never under a finger: deleting
// the rows would cancel a drag.
void DiscoverScreen::tick(lv_timer_t* t) {
  DiscoverScreen* self = (DiscoverScreen*)lv_timer_get_user_data(t);
  bool changed = self->_svc->discoverSeq() != self->_builtSeq || self->_svc->countDiscovered() != self->_builtHeard ||
                 self->_svc->discoverScanning() != self->_builtScanning;
  if (changed && !touching()) self->fill();
}

void DiscoverScreen::deleted(lv_event_t* e) {
  DiscoverScreen* self = (DiscoverScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void DiscoverScreen::backClicked(lv_event_t* e) { ((DiscoverScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
