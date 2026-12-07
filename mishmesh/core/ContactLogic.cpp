#include "ContactLogic.h"
#include <stdio.h>
#include <string.h>

namespace mishmesh {

const char* contactTypeName(uint8_t t) {
  switch (t) {
    case (uint8_t)ContactKind::Chat: return "User";
    case (uint8_t)ContactKind::Repeater: return "Repeater";
    case (uint8_t)ContactKind::Room: return "Room";
    case (uint8_t)ContactKind::Sensor: return "Sensor";
    default: return "Contact";
  }
}

void contactFormatAge(uint32_t secs, char* buf, int n) {
  if (secs < 60) snprintf(buf, n, "%us", (unsigned)secs);
  else if (secs < 3600) snprintf(buf, n, "%um", (unsigned)(secs / 60));
  else if (secs < 86400) snprintf(buf, n, "%uh", (unsigned)(secs / 3600));
  else snprintf(buf, n, "%ud", (unsigned)(secs / 86400));
}

bool findContact(const ContactsService* svc, const uint8_t* key, int keyLen, ContactView& out) {
  if (svc == nullptr) return false;
  for (int i = 0, n = svc->contactCount(); i < n; i++)
    if (svc->contactAt(i, out) && out.pubKey != nullptr && memcmp(out.pubKey, key, keyLen) == 0) return true;
  return false;
}

int32_t contactHeardAgo(const ContactView& v, uint32_t now) {
  uint32_t at = v.heardAt ? v.heardAt : v.lastAdvert;
  return now != 0 && at != 0 && at <= now ? (int32_t)(now - at) : -1;
}

void contactSummary(const ContactView& v, uint32_t now, char* out, int cap) {
  char hops[16], age[12];
  if (!v.hasPath) snprintf(hops, sizeof(hops), "flood");
  else if (v.hops == 0) snprintf(hops, sizeof(hops), "direct");
  else snprintf(hops, sizeof(hops), "%u hop%s", (unsigned)v.hops, v.hops == 1 ? "" : "s");
  int32_t ago = contactHeardAgo(v, now);
  if (ago < 0) {
    snprintf(out, cap, "%s - %s", contactTypeName(v.type), hops);
    return;
  }
  contactFormatAge((uint32_t)ago, age, sizeof(age));
  snprintf(out, cap, "%s - %s - %s ago", contactTypeName(v.type), hops, age);
}

void nameInitials(const char* name, char* out, int cap) {
  int o = 0, words = 0;
  bool start = true;
  for (const char* p = name; *p && words < 2 && o + 5 < cap; p++) {
    if (*p == ' ') {
      start = true;
      continue;
    }
    if (!start) continue;
    start = false;
    words++;
    // A whole UTF-8 sequence, so a non-Latin initial is not cut in half.
    int len = ((uint8_t)*p >= 0xF0) ? 4 : ((uint8_t)*p >= 0xE0) ? 3 : ((uint8_t)*p >= 0xC0) ? 2 : 1;
    int k = 0;
    for (; k < len && p[k]; k++) out[o++] = p[k];
    p += k - 1;
  }
  out[o] = '\0';
  for (int k = 0; k < o; k++)
    if (out[k] >= 'a' && out[k] <= 'z') out[k] -= 32;
}

ContactActions::ContactActions(uint8_t type) : _count(0) {
  bool repeater = type == (uint8_t)ContactKind::Repeater;
  bool talks = type == (uint8_t)ContactKind::Chat || type == (uint8_t)ContactKind::Room;
  if (repeater) _actions[_count++] = Manage;
  // Rooms message through a login.
  if (talks) _actions[_count++] = Message;
  _actions[_count++] = View;
  _actions[_count++] = Rename;
  _actions[_count++] = Favourite;
  _actions[_count++] = Telemetry;
  _actions[_count++] = Permissions;   // who may pull telemetry from us
  if (repeater) _actions[_count++] = Ping;
  _actions[_count++] = SetPath;
  _actions[_count++] = ResetPath;
  if (talks) _actions[_count++] = ClearConvo;
  _actions[_count++] = Delete;
}

const char* ContactActions::label(int i, bool favourite) const {
  switch (at(i)) {
    case Manage: return "Manage";
    case Message: return "Send message";
    case View: return "View details";
    case Rename: return "Rename";
    case Favourite: return favourite ? "Remove from favorites" : "Add to favorites";
    case Telemetry: return "Telemetry";
    case Permissions: return "Permissions";
    case Ping: return "Ping (0 hop)";
    case SetPath: return "Set path";
    case ResetPath: return "Reset path";
    case ClearConvo: return "Clear conversation";
    default: return "Delete contact";
  }
}

static int hexNibble(char ch) {
  if (ch >= '0' && ch <= '9') return ch - '0';
  if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
  return -1;
}

int parseHexPath(const char* text, uint8_t hashSize, uint8_t* out, int outCap) {
  if (hashSize < 1 || hashSize > 3) return -1;
  int bytes = 0, hops = 0;
  const char* p = text;
  while (*p) {
    while (*p == ',' || *p == ' ') p++;
    if (!*p) break;
    for (int b = 0; b < hashSize; b++) {
      int hi = hexNibble(p[0]);
      int lo = hi < 0 ? -1 : hexNibble(p[1]);
      if (hi < 0 || lo < 0 || bytes >= outCap) return -1;
      out[bytes++] = (uint8_t)((hi << 4) | lo);
      p += 2;
    }
    if (*p && *p != ',' && *p != ' ') return -1;   // token longer than hashSize bytes
    if (++hops > 63) return -1;                     // the hop field is 6 bits
  }
  return hops;
}

void formatPath(bool hasPath, const uint8_t* path, uint8_t encodedLen, char* out, int cap) {
  if (!hasPath) {
    snprintf(out, cap, "Flood");
    return;
  }
  int hops = encodedLen & 63;
  int size = (encodedLen >> 6) + 1;
  if (hops == 0 || path == nullptr) {
    snprintf(out, cap, "Direct");
    return;
  }
  int n = snprintf(out, cap, "%d hop%s via ", hops, hops == 1 ? "" : "s");
  for (int h = 0; h < hops && n < cap - 1; h++) {
    if (h > 0) n += snprintf(out + n, cap - n, ",");
    for (int b = 0; b < size && n < cap - 1; b++) n += snprintf(out + n, cap - n, "%02X", path[h * size + b]);
  }
}

bool ContactFilterCache::at(int display, ContactView& out) const {
  ensure();
  if (!_svc || display < 0 || display >= _count) return false;
  return _svc->contactAt(_idx[display], out);
}

void ContactFilterCache::ensure() const {
  if (!_svc) {
    _count = 0;
    return;
  }
  uint32_t seq = _svc->contactsSeq();
  if (_valid && seq == _builtSeq) return;
  _builtSeq = seq;
  _count = 0;
  int n = _svc->contactCount();
  ContactView v;
  for (int i = 0; i < n && _count < MISHMESH_CONTACT_CACHE_MAX; i++) {
    if (!_svc->contactAt(i, v)) continue;
    bool match;
    switch (_filter) {
      case All: match = true; break;
      case Favourites: match = v.isFavourite; break;
      case FavouriteUsers: match = v.isFavourite && v.type == (uint8_t)ContactKind::Chat; break;
      default: match = v.type == (uint8_t)_kind; break;
    }
    if (match) _idx[_count++] = (uint16_t)i;
  }
  _valid = true;
}

int contactsSettingsRows(const AutoAddConfig& c, ContactsSettingsRow* out) {
  int n = 0;
  out[n++] = ContactsSettingsRow::AutoAddAll;
  if (!c.autoAddAll) {
    out[n++] = ContactsSettingsRow::Users;
    out[n++] = ContactsSettingsRow::Repeaters;
    out[n++] = ContactsSettingsRow::Rooms;
    out[n++] = ContactsSettingsRow::Sensors;
  }
  out[n++] = ContactsSettingsRow::Overwrite;
  if (!c.overwriteOldest) out[n++] = ContactsSettingsRow::NotifyFull;
  out[n++] = ContactsSettingsRow::MaxHops;
  out[n++] = ContactsSettingsRow::RemoveNonUsers;
  out[n++] = ContactsSettingsRow::RemoveNonFavourites;
  out[n++] = ContactsSettingsRow::RemoveAll;
  return n;
}

const char* contactsSettingsLabel(ContactsSettingsRow r) {
  static const char* const LABELS[CONTACTS_SETTINGS_ROW_COUNT] = {
    "Auto-add all", "Auto-add Users", "Auto-add Repeaters", "Auto-add Rooms", "Auto-add Sensors",
    "Overwrite oldest", "Notify when full", "Max hops", "Remove non-users", "Remove non-favourites",
    "Remove all contacts"};
  int i = (int)r;
  return i >= 0 && i < CONTACTS_SETTINGS_ROW_COUNT ? LABELS[i] : "";
}

bool contactsSettingsIsToggle(ContactsSettingsRow r) {
  return r <= ContactsSettingsRow::Overwrite || r == ContactsSettingsRow::NotifyFull;
}

bool contactsSettingsToggle(const AutoAddConfig& c, ContactsSettingsRow r) {
  switch (r) {
    case ContactsSettingsRow::AutoAddAll: return c.autoAddAll;
    case ContactsSettingsRow::Users: return c.addChat;
    case ContactsSettingsRow::Repeaters: return c.addRepeater;
    case ContactsSettingsRow::Rooms: return c.addRoom;
    case ContactsSettingsRow::Sensors: return c.addSensor;
    case ContactsSettingsRow::Overwrite: return c.overwriteOldest;
    case ContactsSettingsRow::NotifyFull: return c.notifyWhenFull;
    default: return false;
  }
}

void contactsSettingsSetToggle(AutoAddConfig& c, ContactsSettingsRow r, bool on) {
  switch (r) {
    case ContactsSettingsRow::AutoAddAll: c.autoAddAll = on; break;
    case ContactsSettingsRow::Users: c.addChat = on; break;
    case ContactsSettingsRow::Repeaters: c.addRepeater = on; break;
    case ContactsSettingsRow::Rooms: c.addRoom = on; break;
    case ContactsSettingsRow::Sensors: c.addSensor = on; break;
    case ContactsSettingsRow::Overwrite: c.overwriteOldest = on; break;
    case ContactsSettingsRow::NotifyFull: c.notifyWhenFull = on; break;
    default: break;
  }
}

void maxHopsLabel(int raw, char* out, uint16_t cap) {
  if (raw <= 0) snprintf(out, cap, "No limit");
  else if (raw == 1) snprintf(out, cap, "Direct");
  else if (raw == 2) snprintf(out, cap, "1 hop");
  else snprintf(out, cap, "%d hops", raw - 1);
}

}  // namespace mishmesh
