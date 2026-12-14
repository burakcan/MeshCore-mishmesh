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

bool ContactDetailScreen::load(ContactView& v) {
  _found = findContact(_svc, _key, 6, v);
  if (!_found) return false;
  snprintf(_name, sizeof(_name), "%s", v.name);
  _type = v.type;
  _favourite = v.isFavourite;
  return true;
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
  memcpy(_key, key, PUBKEY_LEN);
  _ping = _path = nullptr;
  ContactView v;
  load(v);

  lv_obj_t* scr = open(nav, _found ? _name : "Contact");
  if (!_found) {
    emptyState(scr, Icon::User, "This contact is gone");
    return scr;
  }
  _star = action(Icon::Star, Star);
  setStar(lv_obj_get_child(_star, 0), _favourite);
  lv_obj_t* list = settingsList(scr);

  char buf[64];
  infoRow(list, "Kind", contactTypeName(_type));
  snprintf(buf, sizeof(buf), "%02X%02X%02X%02X%02X%02X", _key[0], _key[1], _key[2], _key[3], _key[4], _key[5]);
  infoRow(list, "Key", buf);
  int32_t ago = contactHeardAgo(v, app ? app->epochSeconds() : 0);
  if (ago >= 0) {
    char age[12];
    contactFormatAge((uint32_t)ago, age, sizeof(age));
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
    bool drill = a == ContactActions::Message || a == ContactActions::Manage || a == ContactActions::Telemetry ||
                 a == ContactActions::SetPath;
    lv_obj_t* r = row(list, actions.label(i, _favourite), a, drill);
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

void ContactDetailScreen::toggleStar() {
  if (!_svc->setFavourite(_key, !_favourite)) return;
  _favourite = !_favourite;
  setStar(lv_obj_get_child(_star, 0), _favourite);
}

void ContactDetailScreen::permToggled(lv_event_t* e) {
  ContactDetailScreen* self = (ContactDetailScreen*)lv_event_get_user_data(e);
  lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
  self->_svc->setTelemetryPerm(self->_key, (uint8_t)(intptr_t)lv_obj_get_user_data(sw),
                               lv_obj_has_state(sw, LV_STATE_CHECKED));
}

void ContactDetailScreen::ping() {
  if (!_svc->ping(_key)) {
    setText(rowValue(_ping), "Not sent");
    return;
  }
  _pingSeq = _svc->pingSeq();
  _pingAt = lv_tick_get();
  setText(rowValue(_ping), "Waiting...");
  watch(200);
}

void ContactDetailScreen::tick() {
  PingView p;
  char buf[48];
  if (_svc->pingSeq() != _pingSeq && _svc->latestPing(_key, p) && p.replied) {
    snprintf(buf, sizeof(buf), "%u ms, SNR %.1f / %.1f dB", (unsigned)p.rttMs, (double)p.snrUs, (double)p.snrThem);
  } else if (lv_tick_elaps(_pingAt) > PING_TIMEOUT_MS) {
    snprintf(buf, sizeof(buf), "No reply");
  } else {
    return;
  }
  setText(rowValue(_ping), buf);
  unwatch();
}

void ContactDetailScreen::tapped(int id) {
  if (id == Star) {
    toggleStar();
    return;
  }
  switch ((ContactActions::Action)id) {
    case ContactActions::Message:
      if (_type == (uint8_t)ContactKind::Room) _nav->openServer(_key);
      else _nav->openChat(directKey(_key), _name);
      break;
    case ContactActions::Manage: _nav->openServer(_key); break;
    case ContactActions::Rename: _nav->openTextEntry("Rename", _name, RENAME_MAX, renamed, this); break;
    case ContactActions::Telemetry: _nav->openTelemetry(_key); break;
    case ContactActions::Ping: ping(); break;
    case ContactActions::SetPath:
      _nav->openSheet(HASH_SIZES, 3, hashPicked, this, currentHashSize(_svc, _key) - 1);
      break;
    case ContactActions::ResetPath:
      _svc->resetPath(_key);
      showPath();
      _nav->toast("Path reset");
      break;
    case ContactActions::ClearConvo:
      _nav->confirm("Clear conversation?", "Its messages are removed from this device.", "Clear", clearConfirmed, this);
      break;
    case ContactActions::Delete:
      _nav->confirm("Delete this contact?", "It is removed from this device's contacts.", "Delete", deleteConfirmed,
                    this);
      break;
    default: break;
  }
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
  self->_nav->toast("Conversation cleared");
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
