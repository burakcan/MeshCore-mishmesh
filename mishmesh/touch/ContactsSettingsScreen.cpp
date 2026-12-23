#ifdef MISHMESH_TOUCH_UI

#include "ContactsSettingsScreen.h"
#include "Ui.h"
#include <stdio.h>

namespace mishmesh {
namespace touch {

using theme::Token;

// Max hops choices, raw prefs values: 0 no limit, 1 direct, n+1 n hops.
static const uint8_t HOPS[] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 17, 33};
static const int HOP_COUNT = sizeof(HOPS) / sizeof(HOPS[0]);

lv_obj_t* ContactsSettingsScreen::build(ContactsService* svc, Nav* nav) {
  _svc = svc;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Contacts settings", backClicked, this);
  _list = settingsList(scr);
  fill();
  return scr;
}

// Which rows show depends on the toggles, so a toggle rebuilds the list.
void ContactsSettingsScreen::fill() {
  lv_obj_clean(_list);
  if (_svc == nullptr) return;
  AutoAddConfig c = _svc->getAutoAdd();
  ContactsSettingsRow rows[CONTACTS_SETTINGS_ROW_COUNT];
  int n = contactsSettingsRows(c, rows);
  bool cleanup = false;
  for (int i = 0; i < n; i++) {
    ContactsSettingsRow r = rows[i];
    if (r >= ContactsSettingsRow::RemoveNonUsers && !cleanup) {
      groupGap(_list);
      cleanup = true;
    }
    if (contactsSettingsIsToggle(r)) {
      lv_obj_t* sw = switchRow(_list, contactsSettingsLabel(r), contactsSettingsToggle(c, r), toggled, this);
      lv_obj_set_user_data(sw, (void*)(intptr_t)r);
      continue;
    }
    lv_obj_t* row = settingsRow(_list, contactsSettingsLabel(r), rowClicked, this, r == ContactsSettingsRow::MaxHops);
    lv_obj_set_user_data(row, (void*)(intptr_t)r);
    if (r == ContactsSettingsRow::MaxHops) {
      char buf[12];
      maxHopsLabel(c.maxHops, buf, sizeof(buf));
      setText(rowValue(row), buf);
    } else {
      setColor(lv_obj_get_child(row, 0), Token::Danger);
    }
  }
}

void ContactsSettingsScreen::toggled(lv_event_t* e) {
  ContactsSettingsScreen* self = (ContactsSettingsScreen*)lv_event_get_user_data(e);
  lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
  ContactsSettingsRow r = (ContactsSettingsRow)(intptr_t)lv_obj_get_user_data(sw);
  AutoAddConfig c = self->_svc->getAutoAdd();
  contactsSettingsSetToggle(c, r, lv_obj_has_state(sw, LV_STATE_CHECKED));
  self->_svc->setAutoAdd(c);
  if (r == ContactsSettingsRow::AutoAddAll || r == ContactsSettingsRow::Overwrite) {
    // The switch is mid-event; rebuild once it is done.
    lv_async_call([](void* ctx) { ((ContactsSettingsScreen*)ctx)->fill(); }, self);
  }
}

void ContactsSettingsScreen::rowClicked(lv_event_t* e) {
  ContactsSettingsScreen* self = (ContactsSettingsScreen*)lv_event_get_user_data(e);
  ContactsSettingsRow r =
      (ContactsSettingsRow)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (r == ContactsSettingsRow::MaxHops) {
    int checked = -1, current = self->_svc->getAutoAdd().maxHops;
    for (int i = 0; i < HOP_COUNT; i++) {
      maxHopsLabel(HOPS[i], self->_hopLabels[i], sizeof(self->_hopLabels[i]));
      self->_hopRows[i] = self->_hopLabels[i];
      if (HOPS[i] == current) checked = i;
    }
    self->_nav->openSheet(self->_hopRows, HOP_COUNT, hopsPicked, self, checked);
    return;
  }
  self->_pending = r;
  const char* title = r == ContactsSettingsRow::RemoveAll             ? "Remove ALL contacts?"
                      : r == ContactsSettingsRow::RemoveNonFavourites ? "Remove all non-favorites?"
                                                                      : "Remove non-user contacts?";
  self->_nav->confirm(title, "This cannot be undone.", "Remove", removeConfirmed, self);
}

void ContactsSettingsScreen::hopsPicked(void* ctx, int row) {
  ContactsSettingsScreen* self = (ContactsSettingsScreen*)ctx;
  AutoAddConfig c = self->_svc->getAutoAdd();
  c.maxHops = HOPS[row];
  self->_svc->setAutoAdd(c);
  self->fill();
}

void ContactsSettingsScreen::removeConfirmed(void* ctx) {
  ContactsSettingsScreen* self = (ContactsSettingsScreen*)ctx;
  int removed = self->_pending == ContactsSettingsRow::RemoveAll             ? self->_svc->removeAll()
                : self->_pending == ContactsSettingsRow::RemoveNonFavourites ? self->_svc->removeNonFavourites()
                                                                             : self->_svc->removeNonChat();
  char body[24];
  snprintf(body, sizeof(body), "Removed %d", removed);
  self->_nav->changed();
  self->_nav->alert("Done", body);
}

void ContactsSettingsScreen::backClicked(lv_event_t* e) {
  ((ContactsSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
