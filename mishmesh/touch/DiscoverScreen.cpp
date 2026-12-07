#ifdef MISHMESH_TOUCH_UI

#include "DiscoverScreen.h"
#include "ContactRow.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

using theme::Token;

// Repeaters and sensors answer a node discover (ADV_TYPE bits, as mono).
static const uint8_t SCAN_TYPES = (1 << (uint8_t)ContactKind::Repeater) | (1 << (uint8_t)ContactKind::Sensor);
static const char* const ADD[] = {"Add to contacts"};

lv_obj_t* DiscoverScreen::build(ContactsService* svc, AppServices* app, Nav* nav) {
  _svc = svc;
  _app = app;
  _builtSeq = 0;
  _builtHeard = -1;
  lv_obj_t* scr = open(nav, "Discover");
  _scan = action(theme::Icon::Radar, Scan);
  _list = settingsList(scr);
  _empty = emptyState(scr, theme::Icon::Radar, "");
  fill();
  watch(1000);
  return scr;
}

const char* DiscoverScreen::nameFor(const uint8_t* key) const {
  ContactView v;
  for (int i = 0, n = _svc->countDiscovered(); i < n; i++)
    if (_svc->getDiscovered(i, v) && v.pubKey && memcmp(v.pubKey, key, 6) == 0) return v.name;
  for (int i = 0, n = _svc->contactCount(); i < n; i++)
    if (_svc->contactAt(i, v) && v.pubKey && memcmp(v.pubKey, key, 6) == 0) return v.name;
  return nullptr;
}

void DiscoverScreen::addRow(const ContactView& v, const char* detail, const char* note, const uint8_t* key,
                            int& n) {
  if (n >= MAX_ROWS) return;
  lv_obj_t* r = contactRow(_list);
  lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
  fillContactRow(r, v, detail, note);
  memcpy(_keys[n], key, PUBKEY_LEN);
  onTap(r, n++);
}

void DiscoverScreen::fill() {
  if (_svc == nullptr) return;
  _builtSeq = _svc->discoverSeq();
  _builtHeard = _svc->countDiscovered();
  _builtScanning = _svc->discoverScanning();
  lv_obj_clean(_list);
  setEmptyText(_empty, "");
  int n = 0;
  char title[48], detail[48], note[16];

  // A running scan replaces the list until its replies are in.
  setColor(lv_obj_get_child(_scan, 0), _builtScanning ? Token::Accent : Token::Text);
  loading(_builtScanning);
  if (_builtScanning) return;
  int found = _svc->discoverResultCount();
  for (int i = 0; i < found; i++) {
    ContactsService::DiscoverResultView r;
    if (!_svc->getDiscoverResult(i, r) || r.pubKey == nullptr) continue;
    // A reply carries no name; use the one its advert gave, if heard.
    const char* name = nameFor(r.pubKey);
    if (name != nullptr) snprintf(title, sizeof(title), "%s", name);
    else snprintf(title, sizeof(title), "%s %02X%02X%02X", contactTypeName(r.type), r.pubKey[0], r.pubKey[1], r.pubKey[2]);
    ContactView v = {};
    v.name = title;
    v.type = r.type;
    snprintf(note, sizeof(note), "%.1f dB", r.snrX4 / 4.0);
    addRow(v, _svc->isContact(r.pubKey) ? "In contacts" : "New", note, r.pubKey, n);
  }

  if (n > 0) groupGap(_list);
  uint32_t now = _app ? _app->epochSeconds() : 0;
  for (int i = 0; i < _builtHeard; i++) {
    ContactView v;
    if (!_svc->getDiscovered(i, v) || v.pubKey == nullptr) continue;
    contactSummary(v, now, detail, sizeof(detail));
    addRow(v, detail, "", v.pubKey, n);
  }
  if (n == 0) setEmptyText(_empty, "Nothing new heard yet");
}

void DiscoverScreen::scan() {
  if (_svc->startNodeDiscover(SCAN_TYPES)) fill();
  else _nav->toast("Scan not sent. Try again in a moment.");
}

void DiscoverScreen::tapped(int id) {
  if (id == Scan) {
    scan();
    return;
  }
  // The list rebuilds as replies arrive, so keep the key, not the row.
  memcpy(_pickedKey, _keys[id], PUBKEY_LEN);
  if (_svc->isContact(_pickedKey)) _nav->openContact(_pickedKey);
  else _nav->openSheet(ADD, 1, addPicked, this);
}

void DiscoverScreen::addPicked(void* ctx, int row) {
  (void)row;
  DiscoverScreen* self = (DiscoverScreen*)ctx;
  if (self->_screen == nullptr) return;
  bool ok = self->_svc->addDiscovered(self->_pickedKey);
  self->_nav->toast(ok ? "Contact added" : "Not added. The contact list may be full.");
  self->_nav->changed();
  self->fill();
}

// Rebuilt only when something changed, and never under a finger.
void DiscoverScreen::tick() {
  bool changed = _svc->discoverSeq() != _builtSeq || _svc->countDiscovered() != _builtHeard ||
                 _svc->discoverScanning() != _builtScanning;
  if (changed && !touching()) fill();
}

}  // namespace touch
}  // namespace mishmesh

#endif
