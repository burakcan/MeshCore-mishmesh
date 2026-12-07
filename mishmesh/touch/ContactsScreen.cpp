#ifdef MISHMESH_TOUCH_UI

#include "ContactsScreen.h"
#include "ContactRow.h"
#include "State.h"
#include "Ui.h"
#include <stdio.h>
#include <mishmesh/core/Geo.h>

namespace mishmesh {
namespace touch {

using theme::Icon;

// Mono's tab names; All is touch-only.
static const char* const FILTER_LABELS[] = {"All", "Favorites", "Contacts", "Repeaters", "Rooms", "Sensors"};
// The chosen filter survives leaving and coming back.
static uint8_t s_filter = 0;

lv_obj_t* ContactsScreen::build(ContactsService* svc, AppServices* app, Nav* nav) {
  _svc = svc;
  _app = app;
  _nav = nav;
  _cache.bind(svc);
  _hasSelf = svc != nullptr && svc->selfLocation(_selfLat, _selfLon);

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Contacts", backClicked, this);
  headerAction(h, Icon::UserPlus, discoverClicked, this);
  headerAction(h, Icon::Settings, settingsClicked, this);

  lv_obj_t* chips = chipRow(scr);
  for (int i = 0; i < FILTER_COUNT; i++) {
    _chips[i] = chip(chips, FILTER_LABELS[i], chipClicked, this);
    lv_obj_set_user_data(_chips[i], (void*)(intptr_t)i);
  }

  lv_obj_t* list = _list.create(scr, theme::ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::space(3), 0);

  _empty = emptyState(scr, Icon::Users, "");

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // Called once right away, which fills the list.
  lv_subject_add_observer_obj(state::contactsChanged(), changed, scr, this);
  return scr;
}

void ContactsScreen::applyFilter() {
  static const ContactKind KIND[] = {ContactKind::Chat, ContactKind::Chat, ContactKind::Chat,
                                     ContactKind::Repeater, ContactKind::Room, ContactKind::Sensor};
  ContactFilterCache::Filter f = s_filter == All          ? ContactFilterCache::All
                                 : s_filter == Favourites ? ContactFilterCache::Favourites
                                                          : ContactFilterCache::Kind;
  _cache.configure(f, KIND[s_filter]);
}

void ContactsScreen::refresh() {
  // Favorites only shows when there are any; fall back to All when they go.
  bool favs = _svc != nullptr && _svc->countFavourites() > 0;
  if (!favs && s_filter == Favourites) s_filter = All;
  if (favs) lv_obj_remove_flag(_chips[Favourites], LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_chips[Favourites], LV_OBJ_FLAG_HIDDEN);
  for (int i = 0; i < FILTER_COUNT; i++) setChipChecked(_chips[i], i == s_filter);
  applyFilter();
  _shownSeq = _svc ? _svc->contactsSeq() : 0;
  int n = _cache.count();
  _list.setCount(n);
  static const char* const EMPTY[] = {"No contacts", "No favorites", "No contacts", "No repeaters", "No rooms",
                                      "No sensors"};
  setEmptyText(_empty, n == 0 ? EMPTY[s_filter] : "");
}

lv_obj_t* ContactsScreen::makeRow(lv_obj_t* parent) { return contactRow(parent); }

bool ContactsScreen::fillRow(lv_obj_t* row, int index) {
  ContactView v;
  if (!_cache.at(index, v)) return false;
  char detail[48], distance[16] = "";
  contactSummary(v, _app ? _app->epochSeconds() : 0, detail, sizeof(detail));
  if (_hasSelf && v.hasLocation) {
    float km = geoDistanceKm(_selfLat, _selfLon, v.gpsLat, v.gpsLon);
    if (km < 10) snprintf(distance, sizeof(distance), "%.1f km", (double)km);
    else snprintf(distance, sizeof(distance), "%d km", (int)(km + 0.5f));
  }
  fillContactRow(row, v, detail, distance, v.isFavourite);
  return true;
}

// The table can change under the rows before they are refilled; a tap then
// refreshes instead of opening whatever moved into that slot.
void ContactsScreen::rowClicked(int index) {
  if (_svc->contactsSeq() != _shownSeq) {
    refresh();
    return;
  }
  ContactView v;
  if (_cache.at(index, v) && v.pubKey != nullptr) _nav->openContact(v.pubKey);
}

void ContactsScreen::chipClicked(lv_event_t* e) {
  ContactsScreen* self = (ContactsScreen*)lv_event_get_user_data(e);
  s_filter = (uint8_t)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  self->refresh();
  self->_list.scrollToIndex(0, false, false);
}

void ContactsScreen::changed(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  ContactsScreen* self = (ContactsScreen*)lv_observer_get_user_data(o);
  if (self->_screen == lv_observer_get_target_obj(o)) self->refresh();
}

void ContactsScreen::deleted(lv_event_t* e) {
  ContactsScreen* self = (ContactsScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e)) self->_screen = nullptr;
}

void ContactsScreen::backClicked(lv_event_t* e) { ((ContactsScreen*)lv_event_get_user_data(e))->_nav->back(); }
void ContactsScreen::discoverClicked(lv_event_t* e) {
  ((ContactsScreen*)lv_event_get_user_data(e))->_nav->openDiscover();
}
void ContactsScreen::settingsClicked(lv_event_t* e) {
  ((ContactsScreen*)lv_event_get_user_data(e))->_nav->openContactsSettings();
}

}  // namespace touch
}  // namespace mishmesh

#endif
