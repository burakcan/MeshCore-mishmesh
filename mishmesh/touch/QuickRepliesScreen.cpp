#ifdef MISHMESH_TOUCH_UI

#include "QuickRepliesScreen.h"
#include "Ui.h"
#include <mishmesh/core/QuickReplyStore.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

enum Action { Edit, MoveUp, MoveDown, Remove };
static const char* const ACTIONS[] = {"Edit", "Move up", "Move down", "Delete"};

lv_obj_t* QuickRepliesScreen::build(Nav* nav) {
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Quick replies", backClicked, this);
  headerAction(h, theme::Icon::Plus, addClicked, this);
  _list = settingsList(scr);
  fill();
  return scr;
}

void QuickRepliesScreen::fill() {
  lv_obj_clean(_list);
  QuickReplyStore& qr = quickReplyStore();
  if (qr.count() == 0) {
    lv_obj_t* l = label(_list, Type::Body, Token::TextDim, "No quick replies yet. Tap + to add one.");
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_pad_top(l, theme::space(5), 0);
    return;
  }
  for (int i = 0; i < qr.count(); i++) {
    lv_obj_t* r = settingsRow(_list, qr.text(i), rowClicked, this);
    lv_obj_set_user_data(r, (void*)(intptr_t)i);
  }
}

void QuickRepliesScreen::backClicked(lv_event_t* e) { ((QuickRepliesScreen*)lv_event_get_user_data(e))->_nav->back(); }

void QuickRepliesScreen::addClicked(lv_event_t* e) {
  QuickRepliesScreen* self = (QuickRepliesScreen*)lv_event_get_user_data(e);
  if (quickReplyStore().count() >= QuickReplyStore::MAX_ITEMS) {
    self->_nav->alert("List full", "Delete a reply to add another.");
    return;
  }
  self->_nav->openTextEntry("New reply", "", QuickReplyStore::MAX_LEN, added, self);
}

bool QuickRepliesScreen::added(void* ctx, const char* text) {
  (void)ctx;
  quickReplyStore().add(text);
  return true;
}

void QuickRepliesScreen::rowClicked(lv_event_t* e) {
  QuickRepliesScreen* self = (QuickRepliesScreen*)lv_event_get_user_data(e);
  self->_selected = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  self->_nav->openSheet(ACTIONS, 4, actionPicked, self);
}

void QuickRepliesScreen::actionPicked(void* ctx, int row) {
  QuickRepliesScreen* self = (QuickRepliesScreen*)ctx;
  QuickReplyStore& qr = quickReplyStore();
  int i = self->_selected;
  switch (row) {
    case Edit:
      self->_nav->openTextEntry("Edit reply", qr.text(i), QuickReplyStore::MAX_LEN, edited, self);
      return;
    case MoveUp:
    case MoveDown:
      // move() reorders in memory; save() writes the new order.
      if (qr.move(i, row == MoveUp ? i - 1 : i + 1)) qr.save();
      self->fill();
      return;
    default:
      self->_nav->confirm("Delete this reply?", qr.text(i), "Delete", deleteConfirmed, self);
      return;
  }
}

bool QuickRepliesScreen::edited(void* ctx, const char* text) {
  quickReplyStore().set(((QuickRepliesScreen*)ctx)->_selected, text);
  return true;
}

void QuickRepliesScreen::deleteConfirmed(void* ctx) {
  QuickRepliesScreen* self = (QuickRepliesScreen*)ctx;
  quickReplyStore().remove(self->_selected);
  self->fill();
}

}  // namespace touch
}  // namespace mishmesh

#endif
