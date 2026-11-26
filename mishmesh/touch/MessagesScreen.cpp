#ifdef MISHMESH_TOUCH_UI

#include "MessagesScreen.h"
#include "State.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ChatList.h>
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

// "#" for channels, else the first letter of each of the first two words.
static void initials(const ChatRow& r, char* out, size_t cap) {
  if (r.isChannel) { snprintf(out, cap, "#"); return; }
  size_t o = 0;
  bool atWordStart = true;
  int words = 0;
  for (const char* p = r.name; *p && words < 2 && o + 5 < cap; p++) {
    if (*p == ' ') { atWordStart = true; continue; }
    if (!atWordStart) continue;
    atWordStart = false;
    words++;
    // Copy one whole UTF-8 sequence so a non-Latin initial is not cut in half.
    int len = ((uint8_t)*p >= 0xF0) ? 4 : ((uint8_t)*p >= 0xE0) ? 3 : ((uint8_t)*p >= 0xC0) ? 2 : 1;
    for (int k = 0; k < len && p[k]; k++) out[o++] = p[k];
    p += len - 1;
  }
  out[o] = '\0';
  for (size_t k = 0; k < o; k++)
    if (out[k] >= 'a' && out[k] <= 'z') out[k] -= 32;
}

lv_obj_t* MessagesScreen::build(MessagesService* messages, AppServices* app, OpenFn onOpen, BackFn onBack,
                                BackFn onSettings, void* ctx) {
  _messages = messages;
  _app = app;
  _onOpen = onOpen;
  _onBack = onBack;
  _onSettings = onSettings;
  _ctx = ctx;

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Messages", backClicked, this);
  headerAction(h, theme::Icon::Settings, settingsClicked, this);
  lv_obj_t* list = _list.create(scr, theme::ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::space(3), 0);

  _empty = label(scr, Type::Body, Token::TextDim, "No messages yet");
  lv_obj_add_flag(_empty, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_center(_empty);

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

  initials(r, buf, sizeof(buf));
  setText(lv_obj_get_child(lv_obj_get_child(row, ROW_AVATAR), 0), buf);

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
  if (n == 0) lv_obj_remove_flag(_empty, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_empty, LV_OBJ_FLAG_HIDDEN);
}

void MessagesScreen::rowClicked(int index) {
  ChatRow r;
  if (_messages != nullptr && _onOpen && chatRowAt(*_messages, index, r)) _onOpen(_ctx, r.key);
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

void MessagesScreen::backClicked(lv_event_t* e) {
  MessagesScreen* self = (MessagesScreen*)lv_event_get_user_data(e);
  if (self->_onBack) self->_onBack(self->_ctx);
}

void MessagesScreen::settingsClicked(lv_event_t* e) {
  MessagesScreen* self = (MessagesScreen*)lv_event_get_user_data(e);
  if (self->_onSettings) self->_onSettings(self->_ctx);
}

}  // namespace touch
}  // namespace mishmesh

#endif
