#ifdef MISHMESH_TOUCH_UI

#include "ContactPickerScreen.h"
#include "ContactRow.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

lv_obj_t* ContactPickerScreen::build(ContactsService* svc, AppServices* app, Nav* nav, const char* title,
                                     ContactKind kind, Nav::ContactFn pick, void* ctx) {
  _app = app;
  _pick = pick;
  _ctx = ctx;
  _cache.bind(svc);
  _cache.configure(ContactFilterCache::Kind, kind);
  lv_obj_t* scr = open(nav, title);
  lv_obj_t* list = _list.create(scr, theme::ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::space(3), 0);
  int n = _cache.count();
  _list.setCount(n);
  emptyState(scr, contactIcon((uint8_t)kind), n == 0 ? "No contacts yet" : "");
  return scr;
}

lv_obj_t* ContactPickerScreen::makeRow(lv_obj_t* parent) { return contactRow(parent); }

bool ContactPickerScreen::fillRow(lv_obj_t* row, int index) {
  ContactView v;
  if (!_cache.at(index, v)) return false;
  char detail[48];
  contactSummary(v, _app ? _app->epochSeconds() : 0, detail, sizeof(detail));
  fillContactRow(row, v, detail, "", v.isFavourite);
  return true;
}

void ContactPickerScreen::rowClicked(int index) {
  ContactView v;
  if (_cache.at(index, v) && v.pubKey != nullptr) _pick(_ctx, v);
}

}  // namespace touch
}  // namespace mishmesh

#endif
