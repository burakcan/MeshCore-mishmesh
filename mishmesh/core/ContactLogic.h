#pragma once

#include <stdint.h>
#include <mishmesh/core/ContactsService.h>

namespace mishmesh {

// Contact behavior both UIs share: names, actions, paths, list filters and
// the auto-add settings rows.

const char* contactTypeName(uint8_t type);                // "User", "Repeater", ...
void contactFormatAge(uint32_t secs, char* buf, int n);   // "45s", "5m", "2h", "3d"

// By key prefix: keyLen is as many bytes as the caller has (6 in a chat key,
// 4 in a neighbor list).
bool findContact(const ContactsService* svc, const uint8_t* key, int keyLen, ContactView& out);
// Seconds since the contact was last heard, -1 when unknown.
int32_t contactHeardAgo(const ContactView& v, uint32_t now);
// "Repeater - 2 hops - 5m ago"; the age is left out when unknown.
void contactSummary(const ContactView& v, uint32_t now, char* out, int cap);
// The first letters of the first two words, capitals where ASCII.
void nameInitials(const char* name, char* out, int cap);

// A contact's actions in the order both UIs list them. Repeaters lead with
// Manage, people and rooms with Send message.
class ContactActions {
public:
  enum Action : uint8_t {
    Manage, Message, View, Rename, Favourite, Telemetry, Permissions, Ping, SetPath, ResetPath, ClearConvo, Delete
  };
  explicit ContactActions(uint8_t type);
  int count() const { return _count; }
  Action at(int i) const { return i >= 0 && i < _count ? _actions[i] : Delete; }
  const char* label(int i, bool favourite) const;

private:
  Action _actions[12];
  int _count;
};

// Hex hops separated by commas or spaces, hashSize (1-3) bytes each. Returns
// the hop count, or -1 for bad hex, a wrong token length, too many bytes for
// cap, or more than 63 hops.
int parseHexPath(const char* text, uint8_t hashSize, uint8_t* out, int cap);
// "Flood", "Direct", "2 hops via AA,12" from a MeshCore encoded path.
void formatPath(bool hasPath, const uint8_t* path, uint8_t encodedLen, char* out, int cap);

// Upper bound on contacts a filter indexes; matches the largest board's
// MAX_CONTACTS (Wio Tracker L1 = 350). Beyond it contacts are not listed.
#ifndef MISHMESH_CONTACT_CACHE_MAX
#define MISHMESH_CONTACT_CACHE_MAX 350
#endif

// "Display row -> raw contact index" for one filter, rebuilt only when
// ContactsService::contactsSeq() moves, so a list costs an index lookup per
// row instead of a scan of the contact table.
class ContactFilterCache {
public:
  enum Filter : uint8_t { Kind, Favourites, FavouriteUsers, All };
  void bind(ContactsService* svc) {
    _svc = svc;
    _valid = false;
  }
  // Cheap and idempotent: only invalidates on change.
  void configure(Filter f, ContactKind kind) {
    if (f != _filter || kind != _kind) {
      _filter = f;
      _kind = kind;
      _valid = false;
    }
  }
  int count() const {
    ensure();
    return _count;
  }
  bool at(int display, ContactView& out) const;
  int rawIndex(int display) const {
    ensure();
    return display >= 0 && display < _count ? _idx[display] : -1;
  }

private:
  void ensure() const;

  ContactsService* _svc = nullptr;
  Filter _filter = Kind;
  ContactKind _kind = ContactKind::Chat;
  mutable uint16_t _idx[MISHMESH_CONTACT_CACHE_MAX];
  mutable int _count = 0;
  mutable uint32_t _builtSeq = 0;
  mutable bool _valid = false;
};

// Contacts settings rows in display order; per-kind rows only show when not
// adding everything, Notify when full only when not overwriting.
enum class ContactsSettingsRow : uint8_t {
  AutoAddAll, Users, Repeaters, Rooms, Sensors, Overwrite, NotifyFull, MaxHops, RemoveNonUsers,
  RemoveNonFavourites, RemoveAll
};
static const int CONTACTS_SETTINGS_ROW_COUNT = 11;
int contactsSettingsRows(const AutoAddConfig& c, ContactsSettingsRow* out);
const char* contactsSettingsLabel(ContactsSettingsRow r);
bool contactsSettingsIsToggle(ContactsSettingsRow r);
bool contactsSettingsToggle(const AutoAddConfig& c, ContactsSettingsRow r);
void contactsSettingsSetToggle(AutoAddConfig& c, ContactsSettingsRow r, bool on);
void maxHopsLabel(int raw, char* out, uint16_t cap);   // 0 none, 1 direct, n+1 n hops

}  // namespace mishmesh
