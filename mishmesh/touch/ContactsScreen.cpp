#ifdef MISHMESH_TOUCH_UI

#include "ContactsScreen.h"
#include "State.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/Geo.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const int AVATAR = 30;

// Mono's tab names; All is touch-only.
static const char* const FILTER_LABELS[] = {"All", "Favorites", "Contacts", "Repeaters", "Rooms", "Sensors"};
// The chosen filter survives leaving and coming back.
static uint8_t s_filter = 0;

// Children of a row, in the order makeRow() creates them.
enum { ROW_AVATAR, ROW_TEXT, ROW_META };
enum { TEXT_NAME, TEXT_DETAIL };
enum { META_STAR, META_DISTANCE };
enum { AVATAR_TEXT };

static Icon kindIcon(uint8_t type) {
  switch (type) {
    case (uint8_t)ContactKind::Repeater: return Icon::Repeater;
    case (uint8_t)ContactKind::Room: return Icon::Chat;
    case (uint8_t)ContactKind::Sensor: return Icon::Cpu;
    default: return Icon::User;
  }
}

// First letters of the first two words, a whole UTF-8 letter each.
static void initials(const char* name, char* out, size_t cap) {
  size_t o = 0;
  bool start = true;
  int words = 0;
  for (const char* p = name; *p && words < 2 && o + 5 < cap; p++) {
    if (*p == ' ') {
      start = true;
      continue;
    }
    if (!start) continue;
    start = false;
    words++;
    int len = ((uint8_t)*p >= 0xF0) ? 4 : ((uint8_t)*p >= 0xE0) ? 3 : ((uint8_t)*p >= 0xC0) ? 2 : 1;
    for (int k = 0; k < len && p[k]; k++) out[o++] = p[k];
    p += len - 1;
  }
  out[o] = '\0';
  for (size_t k = 0; k < o; k++)
    if (out[k] >= 'a' && out[k] <= 'z') out[k] -= 32;
}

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

  _empty = label(scr, Type::Body, Token::TextDim, "");
  lv_obj_add_flag(_empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_align(_empty, LV_ALIGN_CENTER, 0, theme::space(5));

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
  static const char* const EMPTY[] = {"No contacts", "No favourites", "No contacts", "No repeaters", "No rooms",
                                      "No sensors"};
  setText(_empty, n == 0 ? EMPTY[s_filter] : "");
}

lv_obj_t* ContactsScreen::makeRow(lv_obj_t* parent) {
  lv_obj_t* row = listRow(parent);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  avatar(row, AVATAR);

  lv_obj_t* text = box(row);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  oneLine(label(text, Type::Body, Token::Text, ""));
  oneLine(label(text, Type::Caption, Token::TextDim, ""));

  lv_obj_t* meta = box(row);
  lv_obj_set_size(meta, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(meta, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(meta, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  label(meta, Type::Body, Token::Text, STAR_ON);
  label(meta, Type::Caption, Token::TextDim, "");
  return row;
}

bool ContactsScreen::fillRow(lv_obj_t* row, int index) {
  ContactView v;
  if (!_cache.at(index, v)) return false;
  char buf[48];

  // Users show initials; the rest show what kind they are.
  lv_obj_t* av = lv_obj_get_child(row, ROW_AVATAR);
  lv_obj_t* avText = lv_obj_get_child(av, AVATAR_TEXT);
  bool person = v.type == (uint8_t)ContactKind::Chat;
  if (person) {
    initials(v.name, buf, sizeof(buf));
    lv_obj_set_style_text_font(avText, theme::font(Type::BodyStrong), 0);
    setText(avText, buf);
  } else {
    lv_obj_set_style_text_font(avText, theme::iconFont(16), 0);
    setText(avText, theme::icon(kindIcon(v.type)));
  }

  lv_obj_t* text = lv_obj_get_child(row, ROW_TEXT);
  setText(lv_obj_get_child(text, TEXT_NAME), v.name);

  char hops[16], age[12];
  if (!v.hasPath) snprintf(hops, sizeof(hops), "flood");
  else if (v.hops == 0) snprintf(hops, sizeof(hops), "direct");
  else snprintf(hops, sizeof(hops), "%u hop%s", (unsigned)v.hops, v.hops == 1 ? "" : "s");
  uint32_t now = _app ? _app->epochSeconds() : 0;
  uint32_t heard = v.heardAt ? v.heardAt : v.lastAdvert;
  if (now != 0 && heard != 0 && heard <= now) {
    contactFormatAge(now - heard, age, sizeof(age));
    snprintf(buf, sizeof(buf), "%s - %s - %s ago", contactTypeName(v.type), hops, age);
  } else {
    snprintf(buf, sizeof(buf), "%s - %s", contactTypeName(v.type), hops);
  }
  setText(lv_obj_get_child(text, TEXT_DETAIL), buf);

  lv_obj_t* meta = lv_obj_get_child(row, ROW_META);
  lv_obj_t* star = lv_obj_get_child(meta, META_STAR);
  if (v.isFavourite) lv_obj_remove_flag(star, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(star, LV_OBJ_FLAG_HIDDEN);
  buf[0] = '\0';
  if (_hasSelf && v.hasLocation) {
    float km = geoDistanceKm(_selfLat, _selfLon, v.gpsLat, v.gpsLon);
    if (km < 10) snprintf(buf, sizeof(buf), "%.1f km", (double)km);
    else snprintf(buf, sizeof(buf), "%d km", (int)(km + 0.5f));
  }
  setText(lv_obj_get_child(meta, META_DISTANCE), buf);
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
