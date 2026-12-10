#ifdef MISHMESH_TOUCH_UI

#include "AdvertScreen.h"
#include "ContactRow.h"
#include "Ui.h"
#include <string.h>
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

using theme::Icon;

static const char* const ADD[] = {"Add to contacts"};

lv_obj_t* AdvertScreen::build(ContactsService* svc, AppServices* app, Nav* nav) {
  _svc = svc;
  _app = app;
  lv_obj_t* scr = open(nav, "Advert");
  action(Icon::Settings, Settings);

  lv_obj_t* send = box(scr);
  lv_obj_set_size(send, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(send, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_ver(send, theme::space(2), 0);
  lv_obj_set_style_pad_column(send, theme::space(3), 0);
  lv_obj_set_flex_flow(send, LV_FLEX_FLOW_ROW);
  lv_obj_t* zeroHop = actionButton(send, Icon::Radio, "Zero hop", false, nullptr, nullptr);
  lv_obj_t* flood = actionButton(send, Icon::Megaphone, "Flood", true, nullptr, nullptr);
  lv_obj_t* buttons[] = {zeroHop, flood};
  for (lv_obj_t* b : buttons) {
    lv_obj_remove_state(b, LV_STATE_DISABLED);
    lv_obj_set_flex_grow(b, 1);
  }
  onTap(zeroHop, ZeroHop);
  onTap(flood, Flood);

  _list = settingsList(scr);
  _empty = emptyState(scr, Icon::Radio, "");
  lv_obj_align(_empty, LV_ALIGN_CENTER, 0, theme::HEADER_H);
  fill();
  watch(1000);
  return scr;
}

// Adverts carry no sequence number: what the rows show is compared instead,
// with ages to the minute.
uint32_t AdvertScreen::fingerprint() const {
  uint32_t h = _app ? _app->epochSeconds() / 60 : 0;
  ContactView v;
  for (int i = 0; _svc != nullptr && i < MAX_ROWS && _svc->getRecentAdvert(i, v); i++) h = h * 31 + v.heardAt;
  return h;
}

void AdvertScreen::fill() {
  _shown = fingerprint();
  int32_t y = lv_obj_get_scroll_y(_list);
  lv_obj_clean(_list);
  uint32_t now = _app ? _app->epochSeconds() : 0;
  ContactView v;
  int n = 0;
  for (; _svc != nullptr && n < MAX_ROWS && _svc->getRecentAdvert(n, v) && v.pubKey != nullptr; n++) {
    lv_obj_t* r = contactRow(_list);
    lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
    char detail[48];
    contactSummary(v, now, detail, sizeof(detail));
    fillContactRow(r, v, detail, _svc->isContact(v.pubKey) ? "" : "New");
    memcpy(_keys[n], v.pubKey, PUBKEY_LEN);
    onTap(r, n);
  }
  setEmptyText(_empty, n == 0 ? "No adverts heard yet" : "");
  lv_obj_update_layout(_list);
  lv_obj_scroll_to_y(_list, y, LV_ANIM_OFF);
}

void AdvertScreen::tick() {
  if (!touching() && fingerprint() != _shown) fill();
}

void AdvertScreen::tapped(int id) {
  if (id == Settings) {
    _nav->openSettingsSection(SettingsSection::Advert);
    return;
  }
  if (id == ZeroHop || id == Flood) {
    bool ok = _app != nullptr && _app->sendAdvert(id == Flood);
    _nav->toast(!ok ? "Advert not sent" : id == Flood ? "Flood advert sent" : "Zero-hop advert sent");
    return;
  }
  // The list can move under the sheet, so the key is kept, not the row.
  memcpy(_pickedKey, _keys[id], PUBKEY_LEN);
  if (_svc->isContact(_pickedKey)) _nav->openContact(_pickedKey);
  else _nav->openSheet(ADD, 1, addPicked, this);
}

void AdvertScreen::addPicked(void* ctx, int row) {
  (void)row;
  AdvertScreen* self = (AdvertScreen*)ctx;
  if (self->_screen == nullptr) return;
  bool ok = self->_svc->addDiscovered(self->_pickedKey);
  self->_nav->toast(ok ? "Contact added" : "Not added. The contact list may be full.");
  self->_nav->changed();
  self->fill();
}

}  // namespace touch
}  // namespace mishmesh

#endif
