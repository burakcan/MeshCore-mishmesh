#ifdef MISHMESH_TOUCH_UI

#include "ContactDetailScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/Geo.h>
#include <mishmesh/core/MsgTypes.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const uint32_t PING_TIMEOUT_MS = 12000;   // as mono
static const int RENAME_MAX = 31;   // ContactInfo.name is 32 bytes with its NUL
// 63 one-byte hops written out: 63 * "AA," less the last comma.
static const int PATH_TEXT_MAX = 63 * 3 - 1;

static uint8_t currentHashSize(ContactsService* svc, const uint8_t* key) {
  uint8_t path[PATH_MAX_BYTES];
  uint8_t encoded = 0;
  return svc->getPath(key, path, encoded) && (encoded & 63) ? pathHashSize(encoded) : 1;
}
static const char* const HASH_SIZES[] = {"1-byte hashes (up to 63 hops)", "2-byte hashes (up to 32 hops)",
                                         "3-byte hashes (up to 21 hops)"};

bool ContactDetailScreen::load() {
  _found = false;
  if (_svc == nullptr) return false;
  int n = _svc->contactCount();
  ContactView v;
  for (int i = 0; i < n; i++) {
    if (!_svc->contactAt(i, v) || v.pubKey == nullptr || memcmp(v.pubKey, _key, 6) != 0) continue;
    snprintf(_name, sizeof(_name), "%s", v.name);
    _type = v.type;
    _favourite = v.isFavourite;
    _found = true;
    return true;
  }
  return false;
}

void ContactDetailScreen::infoRow(lv_obj_t* list, const char* text, const char* value) {
  lv_obj_t* r = box(list);
  lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_ver(r, theme::space(1), 0);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(r, theme::space(3), 0);
  lv_obj_t* l = label(r, Type::Small, Token::TextDim, text);
  lv_obj_set_width(l, 70);
  lv_obj_t* v = label(r, Type::Small, Token::Text, value);
  lv_obj_set_flex_grow(v, 1);
  lv_label_set_long_mode(v, LV_LABEL_LONG_MODE_WRAP);
}

void ContactDetailScreen::showPath() {
  uint8_t path[PATH_MAX_BYTES];
  uint8_t encoded = 0;
  bool has = _svc->getPath(_key, path, encoded);
  char buf[64];
  formatPath(has, path, encoded, buf, sizeof(buf));
  setText(rowValue(_path), buf);
}

lv_obj_t* ContactDetailScreen::build(ContactsService* svc, AppServices* app, Nav* nav, const uint8_t* key) {
  _svc = svc;
  _app = app;
  _nav = nav;
  memcpy(_key, key, PUBKEY_LEN);
  _ping = nullptr;
  // A screen still sliding out shares this instance; its timer goes first.
  if (_poll != nullptr) lv_timer_delete(_poll);
  _poll = nullptr;
  load();

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, _found ? _name : "Contact", backClicked, this);
  _star = headerAction(h, Icon::Star, starClicked, this);
  setStar(lv_obj_get_child(_star, 0), _favourite);
  lv_obj_t* list = settingsList(scr);
  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  if (!_found) {
    label(list, Type::Body, Token::TextDim, "This contact is gone.");
    return scr;
  }

  ContactView v;
  for (int i = 0, n = svc->contactCount(); i < n; i++)
    if (svc->contactAt(i, v) && memcmp(v.pubKey, _key, 6) == 0) break;
  char buf[64];
  infoRow(list, "Kind", contactTypeName(_type));
  snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X", _key[0], _key[1], _key[2], _key[3], _key[4], _key[5]);
  infoRow(list, "Key", buf);
  uint32_t now = app ? app->epochSeconds() : 0;
  uint32_t heard = v.heardAt ? v.heardAt : v.lastAdvert;
  if (now && heard && heard <= now) {
    char age[12];
    contactFormatAge(now - heard, age, sizeof(age));
    snprintf(buf, sizeof(buf), "%s ago", age);
  } else {
    snprintf(buf, sizeof(buf), "Unknown");
  }
  infoRow(list, "Heard", buf);
  int32_t lat, lon;
  if (!v.hasLocation) snprintf(buf, sizeof(buf), "Unknown");
  else if (svc->selfLocation(lat, lon))
    snprintf(buf, sizeof(buf), "%.1f km away", (double)geoDistanceKm(lat, lon, v.gpsLat, v.gpsLon));
  else snprintf(buf, sizeof(buf), "%.5f, %.5f", v.gpsLat / 1e6, v.gpsLon / 1e6);
  infoRow(list, "Location", buf);

  groupGap(list);
  ContactActions actions(_type);
  for (int i = 0; i < actions.count(); i++) {
    ContactActions::Action a = actions.at(i);
    // The card above is View details, the header star Favourite, and the
    // switches below Permissions.
    if (a == ContactActions::View || a == ContactActions::Favourite || a == ContactActions::Permissions) continue;
    lv_obj_t* r = settingsRow(list, actions.label(i, _favourite), actionClicked, this,
                              a == ContactActions::Telemetry || a == ContactActions::SetPath);
    lv_obj_set_user_data(r, (void*)(intptr_t)a);
    bool later = a == ContactActions::Manage || (a == ContactActions::Message && _type == (uint8_t)ContactKind::Room);
    if (later) {
      // Server login arrives with the next update.
      lv_obj_add_state(r, LV_STATE_DISABLED);
      setColor(lv_obj_get_child(r, 0), Token::TextDim);
    }
    if (a == ContactActions::Delete || a == ContactActions::ClearConvo) setColor(lv_obj_get_child(r, 0), Token::Danger);
    if (a == ContactActions::SetPath) _path = r;
    if (a == ContactActions::Ping) _ping = r;
  }
  if (_path) showPath();

  groupGap(list);
  static const char* const PERM_LABELS[] = {"Allow telemetry", "Include location", "Include sensors"};
  static const uint8_t PERM_BITS[] = {TelemPermBase, TelemPermLocation, TelemPermEnvironment};
  uint8_t perms = svc->getTelemetryPerms(_key);
  for (int i = 0; i < 3; i++) {
    lv_obj_t* sw = switchRow(list, PERM_LABELS[i], (perms & PERM_BITS[i]) != 0, permToggled, this);
    lv_obj_set_user_data(sw, (void*)(intptr_t)PERM_BITS[i]);
  }
  return scr;
}

void ContactDetailScreen::backClicked(lv_event_t* e) { ((ContactDetailScreen*)lv_event_get_user_data(e))->_nav->back(); }

void ContactDetailScreen::starClicked(lv_event_t* e) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_event_get_user_data(e);
  if (!self->_found || !self->_svc->setFavourite(self->_key, !self->_favourite)) return;
  self->_favourite = !self->_favourite;
  setStar(lv_obj_get_child(self->_star, 0), self->_favourite);
}

void ContactDetailScreen::permToggled(lv_event_t* e) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_event_get_user_data(e);
  lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
  self->_svc->setTelemetryPerm(self->_key, (uint8_t)(intptr_t)lv_obj_get_user_data(sw),
                               lv_obj_has_state(sw, LV_STATE_CHECKED));
}

void ContactDetailScreen::actionClicked(lv_event_t* e) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_event_get_user_data(e);
  ContactsService* svc = self->_svc;
  switch ((ContactActions::Action)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e))) {
    case ContactActions::Message:
      self->_nav->openChat(directKey(self->_key), self->_name);
      break;
    case ContactActions::Rename:
      self->_nav->openTextEntry("Rename", self->_name, RENAME_MAX, renamed, self);
      break;
    case ContactActions::Telemetry:
      self->_nav->openTelemetry(self->_key);
      break;
    case ContactActions::Ping:
      if (!svc->ping(self->_key)) {
        setText(rowValue(self->_ping), "Not sent");
        break;
      }
      self->_pingSeq = svc->pingSeq();
      self->_pingAt = lv_tick_get();
      setText(rowValue(self->_ping), "Waiting...");
      if (self->_poll == nullptr) self->_poll = lv_timer_create(pollTick, 200, self);
      break;
    case ContactActions::SetPath:
      self->_nav->openSheet(HASH_SIZES, 3, hashPicked, self, currentHashSize(svc, self->_key) - 1);
      break;
    case ContactActions::ResetPath:
      svc->resetPath(self->_key);
      self->showPath();
      break;
    case ContactActions::ClearConvo:
      self->_nav->confirm("Clear conversation?", "Its messages are removed from this device.", "Clear",
                          clearConfirmed, self);
      break;
    case ContactActions::Delete:
      self->_nav->confirm("Delete this contact?", "It is removed from this device's contacts.", "Delete",
                          deleteConfirmed, self);
      break;
    default:
      break;
  }
}

void ContactDetailScreen::pollTick(lv_timer_t* t) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_timer_get_user_data(t);
  PingView p;
  char buf[48];
  if (self->_svc->pingSeq() != self->_pingSeq && self->_svc->latestPing(self->_key, p) && p.replied) {
    snprintf(buf, sizeof(buf), "%u ms, SNR %.1f / %.1f dB", (unsigned)p.rttMs, (double)p.snrUs, (double)p.snrThem);
  } else if (lv_tick_elaps(self->_pingAt) > PING_TIMEOUT_MS) {
    snprintf(buf, sizeof(buf), "No reply");
  } else {
    return;
  }
  setText(rowValue(self->_ping), buf);
  lv_timer_delete(t);
  self->_poll = nullptr;
}

void ContactDetailScreen::deleted(lv_event_t* e) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  if (self->_poll != nullptr) lv_timer_delete(self->_poll);
  self->_poll = nullptr;
  self->_screen = nullptr;
}

// The detail is rebuilt on return from the text entry, so it shows the new name.
bool ContactDetailScreen::renamed(void* ctx, const char* text) {
  ContactDetailScreen* self = (ContactDetailScreen*)ctx;
  if (text[0] != '\0') self->_svc->renameContact(self->_key, text);
  return true;
}

// The current path prefills the entry when it uses the chosen hash size.
void ContactDetailScreen::hashPicked(void* ctx, int row) {
  ContactDetailScreen* self = (ContactDetailScreen*)ctx;
  self->_hashSize = (uint8_t)(row + 1);
  self->_pathHex[0] = '\0';
  uint8_t path[PATH_MAX_BYTES];
  uint8_t encoded = 0;
  if (self->_svc->getPath(self->_key, path, encoded) && pathHashSize(encoded) == self->_hashSize) {
    int o = 0;
    int hop = self->_hashSize * 2 + 1;   // hex digits plus the comma
    for (int h = 0; h < (encoded & 63) && o + hop < (int)sizeof(self->_pathHex); h++) {
      if (h > 0) self->_pathHex[o++] = ',';
      for (int b = 0; b < self->_hashSize; b++)
        o += snprintf(self->_pathHex + o, sizeof(self->_pathHex) - o, "%02X", path[h * self->_hashSize + b]);
    }
    self->_pathHex[o] = '\0';
  }
  self->_nav->openTextEntry("Path", self->_pathHex, PATH_TEXT_MAX, pathEntered, self);
}

bool ContactDetailScreen::pathEntered(void* ctx, const char* text) {
  ContactDetailScreen* self = (ContactDetailScreen*)ctx;
  uint8_t path[PATH_MAX_BYTES];
  int hops = parseHexPath(text, self->_hashSize, path, PATH_MAX_BYTES);
  if (hops < 0) {
    // Stay in the entry so the typing is not lost.
    self->_nav->alert("Invalid path", "Hex hops separated by commas, each as long as the hash size.");
    return false;
  }
  uint8_t encoded = (uint8_t)(((self->_hashSize - 1) << 6) | (hops & 63));
  if (!self->_svc->setPath(self->_key, path, encoded)) self->_nav->alert("Path not saved", "The contact could not be updated.");
  return true;
}

void ContactDetailScreen::clearConfirmed(void* ctx) {
  ContactDetailScreen* self = (ContactDetailScreen*)ctx;
  self->_svc->clearConversation(self->_key);
  self->_nav->changed();
}

void ContactDetailScreen::deleteConfirmed(void* ctx) {
  ContactDetailScreen* self = (ContactDetailScreen*)ctx;
  uint8_t key[PUBKEY_LEN];
  memcpy(key, self->_key, PUBKEY_LEN);
  ContactsService* svc = self->_svc;
  Nav* nav = self->_nav;
  nav->back();
  svc->deleteContact(key);
  nav->changed();
}

}  // namespace touch
}  // namespace mishmesh

#endif
