#ifdef MISHMESH_TOUCH_UI

#include "MessagesScreen.h"
#include "State.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/TimeFormat.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int AVATAR = 30;
static const int BADGE_H = 16;

// Children of a row, in the order makeRow() creates them.
enum { ROW_AVATAR, ROW_TEXT, ROW_META };
enum { TEXT_NAME, TEXT_PREVIEW };
enum { META_TIME, META_BADGE };

// With nothing unread the sheet starts at the second row.
enum HeldRow { AllRead, Unread, Settings, Delete, HELD_COUNT };
static const char* const HELD_ROWS[HELD_COUNT] = {"Mark all as read", "Mark unread", "Chat settings", "Delete chat"};

lv_obj_t* MessagesScreen::build(MessagesService* messages, AppServices* app, Nav* nav) {
  _messages = messages;
  _app = app;
  _nav = nav;

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Messages", backClicked, this);
  headerAction(h, theme::Icon::Plus, newClicked, this);
  headerAction(h, theme::Icon::Settings, settingsClicked, this);
  lv_obj_t* list = _list.create(scr, theme::ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::space(3), 0);

  _empty = emptyState(scr, theme::Icon::Chat, "");

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // Called once right away, which fills the list.
  lv_subject_add_observer_obj(state::messagesChanged(), changed, scr, this);
  // Relative times ("2m") move on with the clock even when no message arrives.
  lv_subject_add_observer_obj(state::clock(), clockTicked, scr, this);
  return scr;
}

lv_obj_t* MessagesScreen::makeRow(lv_obj_t* parent) {
  lv_obj_t* row = listRow(parent);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  avatar(row, AVATAR);

  lv_obj_t* text = box(row);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  oneLine(label(text, Type::Body, Token::Text, ""));
  oneLine(label(text, Type::Small, Token::TextDim, ""));

  lv_obj_t* meta = box(row);
  lv_obj_set_size(meta, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(meta, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(meta, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_row(meta, theme::space(0), 0);
  label(meta, Type::Caption, Token::TextDim, "");
  badge(meta, BADGE_H);
  return row;
}

bool MessagesScreen::fillRow(lv_obj_t* row, int index) {
  ChatRow r;
  if (_messages == nullptr || !chatRowAt(*_messages, index, r)) return false;
  char buf[PREVIEW_LEN + 8];

  if (r.isChannel) snprintf(buf, sizeof(buf), "#");
  else nameInitials(r.name, buf, sizeof(buf));
  setAvatarText(lv_obj_get_child(row, ROW_AVATAR), buf);

  lv_obj_t* text = lv_obj_get_child(row, ROW_TEXT);
  lv_obj_t* name = lv_obj_get_child(text, TEXT_NAME);
  setText(name, r.name);
  setType(name, r.unread > 0 ? Type::BodyStrong : Type::Body);
  formatMentions(r.preview, buf, sizeof(buf));
  setText(lv_obj_get_child(text, TEXT_PREVIEW), buf);

  lv_obj_t* meta = lv_obj_get_child(row, ROW_META);
  buf[0] = '\0';
  uint32_t now = _app ? _app->epochSeconds() : 0;
  if (now != 0 && r.lastTime != 0)
    formatStamp(buf, sizeof(buf), r.lastTime, now, _app->tzOffsetMinutes(), _app->timeFormat12h());
  setText(lv_obj_get_child(meta, META_TIME), buf);
  lv_obj_t* badge = lv_obj_get_child(meta, META_BADGE);
  if (r.unread == 0) {
    lv_obj_add_flag(badge, LV_OBJ_FLAG_HIDDEN);
  } else {
    if (r.unread > 99) snprintf(buf, sizeof(buf), "99+");
    else snprintf(buf, sizeof(buf), "%u", (unsigned)r.unread);
    setText(lv_obj_get_child(badge, 0), buf);
    lv_obj_remove_flag(badge, LV_OBJ_FLAG_HIDDEN);
  }
  return true;
}

void MessagesScreen::refresh() {
  if (_messages == nullptr) return;
  int n = _messages->convoCount();
  if (n > MAX_CONVOS) n = MAX_CONVOS;
  _list.setCount(n);
  setEmptyText(_empty, n == 0 ? "No chats yet" : "");
}

void MessagesScreen::rowClicked(int index) {
  ChatRow r;
  if (_messages != nullptr && chatRowAt(*_messages, index, r)) _nav->openChat(r.key, r.name);
}

bool MessagesScreen::rowHeld(int index) {
  ChatRow r;
  if (_messages == nullptr || !chatRowAt(*_messages, index, r)) return false;
  _heldKey = r.key;
  _heldFirst = _messages->totalUnread() > 0 ? AllRead : Unread;
  _nav->openSheet(HELD_ROWS + _heldFirst, HELD_COUNT - _heldFirst, heldPicked, this);
  return true;
}

void MessagesScreen::heldPicked(void* ctx, int row) {
  MessagesScreen* self = (MessagesScreen*)ctx;
  if (self->_messages == nullptr) return;
  row += self->_heldFirst;
  if (row == AllRead) {
    self->_messages->markAllRead();
    self->_nav->changed();
  } else if (row == Unread) {
    self->_messages->markUnread(self->_heldKey);
    self->_nav->changed();
  } else if (row == Settings) {
    self->_nav->openChatSettings(self->_heldKey);
  } else {
    self->_nav->confirm("Delete this chat?", "The chat and its messages are removed.", "Delete", deleteConfirmed,
                        self);
  }
}

void MessagesScreen::deleteConfirmed(void* ctx) {
  MessagesScreen* self = (MessagesScreen*)ctx;
  if (self->_messages == nullptr) return;
  self->_messages->deleteConvo(self->_heldKey);
  self->_nav->changed();
}

void MessagesScreen::changed(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  MessagesScreen* self = (MessagesScreen*)lv_observer_get_user_data(o);
  // An older Messages screen sliding out still observes; only the current one refills.
  if (self->_screen == lv_observer_get_target_obj(o)) self->refresh();
}

void MessagesScreen::clockTicked(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  MessagesScreen* self = (MessagesScreen*)lv_observer_get_user_data(o);
  if (self->_screen == lv_observer_get_target_obj(o)) self->_list.refill();
}

void MessagesScreen::deleted(lv_event_t* e) {
  MessagesScreen* self = (MessagesScreen*)lv_event_get_user_data(e);
  lv_obj_t* scr = (lv_obj_t*)lv_event_get_target(e);
  // A newer Messages screen may already be up while this one slides out.
  if (self->_screen == scr) {
    self->_screen = nullptr;
    self->_messages = nullptr;
  }
}

void MessagesScreen::backClicked(lv_event_t* e) { ((MessagesScreen*)lv_event_get_user_data(e))->_nav->back(); }

void MessagesScreen::newClicked(lv_event_t* e) {
  MessagesScreen* self = (MessagesScreen*)lv_event_get_user_data(e);
  self->_newChat.start(self->_messages, self->_nav);
}

void MessagesScreen::settingsClicked(lv_event_t* e) {
  ((MessagesScreen*)lv_event_get_user_data(e))->_nav->openMessagesSettings();
}

}  // namespace touch
}  // namespace mishmesh

#endif
