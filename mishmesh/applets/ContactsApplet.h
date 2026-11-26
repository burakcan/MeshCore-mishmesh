#pragma once

#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/TabBar.h>
#include <mishmesh/applets/settings/ContactsSettingsPanel.h>

namespace mishmesh {

typedef void (*ContactPickFn)(void* ctx, const uint8_t* pubKey);

// ListModel over one contact kind, resolved through the shared filter cache.
class ContactListModel : public ListModel {
  ContactFilterCache* _cache;
  ContactKind         _kind;
  uint16_t            _icon;
  void sync() const { if (_cache) _cache->configure(ContactFilterCache::Kind, _kind); }
public:
  ContactListModel() : _cache(nullptr), _kind(ContactKind::Chat), _icon(0) {}
  void bind(ContactFilterCache* cache, ContactKind k, uint16_t icon) { _cache = cache; _kind = k; _icon = icon; }
  ContactKind kind() const { return _kind; }
  int count() const override { sync(); return _cache ? _cache->count() : 0; }
  const char* label(int i) const override;
  uint16_t icon(int) const override { return _icon; }
};

// Favourites span all kinds; each row carries its own contact-type icon.
class FavouritesListModel : public ListModel {
  ContactFilterCache* _cache;
  bool                _usersOnly;
  void sync() const {
    if (_cache) _cache->configure(_usersOnly ? ContactFilterCache::FavouriteUsers
                                             : ContactFilterCache::Favourites, ContactKind::Chat);
  }
public:
  FavouritesListModel() : _cache(nullptr), _usersOnly(false) {}
  void bind(ContactFilterCache* cache) { _cache = cache; }
  void setUsersOnly(bool u) { _usersOnly = u; }
  int rawIndex(int filtered) const { sync(); return _cache ? _cache->rawIndex(filtered) : -1; }
  int count() const override { sync(); return _cache ? _cache->count() : 0; }
  const char* label(int i) const override;
  uint16_t icon(int i) const override;
};

// Discovered (seen-but-not-added) nodes, with a leading "Discover nodes" action row
// (row 0) that launches the active-discovery screen; per-row contact-type icons follow.
class DiscoverListModel : public ListModel {
  ContactsService* _svc;
public:
  DiscoverListModel() : _svc(nullptr) {}
  void bind(ContactsService* svc) { _svc = svc; }
  int count() const override { return 1 + (_svc ? _svc->countDiscovered() : 0); }
  const char* label(int i) const override;
  uint16_t icon(int i) const override;
  bool isButton(int i) const override { return i == 0; }
};

class ContactsApplet : public Applet {
  // What a given tab shows. The Favourites tab exists only when there are
  // favourites, so tab indices shift; a slot per tab records its meaning.
  enum class TabKind : uint8_t { Favourites, Kind, Discovered, Settings };
  struct TabSlot { TabKind kind; ContactKind contactKind; };

  AppletHost*           _host;
  ContactsService*      _svc;
  AppServices*          _app = nullptr;   // for the tab-bar battery decoration
  char                  _battBuf[8] = {0};
  TabBar                _tabs;
  ListMenu              _list;
  ContactFilterCache    _cache;         // shared row-index cache for the active tab
  ContactListModel      _models[4];     // Chat/Repeater/Room/Sensor
  FavouritesListModel   _favs;
  DiscoverListModel     _discover;
  TabSlot               _slots[8];      // parallel to the tabs
  int                   _slotCount;
  bool                  _pickMode;        // picker: only Favourites(users) + Contacts(users), select -> thread
  bool                  _pickRequested;   // one-shot, consumed by onStart
  ContactPickFn         _pickFn = nullptr;
  void*                 _pickCtx = nullptr;

  const TabSlot& currentSlot() const { return _slots[_tabs.selected()]; }
  bool settingsTab() const { return currentSlot().kind == TabKind::Settings; }
  void rebuildTabs();    // (re)build the tab set; the Favourites tab is conditional
  void syncListToTab();

public:
  ContactsApplet();
  void onStart(AppletContext& ctx) override;
  void onForeground() override;
  int  onRender(Canvas& c) override;
  bool onInput(InputEvent ev) override;
  void beginPick() { _pickRequested = true; _pickFn = nullptr; _pickCtx = nullptr; }
  void configurePick(ContactPickFn fn, void* ctx) { _pickFn = fn; _pickCtx = ctx; _pickRequested = true; }
  int  tabCountForTest() const { return _slotCount; }
  bool pickModeForTest() const { return _pickMode; }
};

ContactsApplet& contactsApplet();   // shared static instance

}  // namespace mishmesh
