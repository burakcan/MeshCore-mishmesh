#ifdef MISHMESH_TOUCH_UI

#include "ThreadScreen.h"
#include "State.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/TimeFormat.h>

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

static const int BAR_H = 44;
static const int JUMP = 36;
// Mentions show as "@name"; formatting never makes text longer.
static const int TEXT_CAP = MAX_TEXT + 1;

// Children of a row and of its bubble, in the order makeRow() creates them.
enum { ROW_DIVIDER, ROW_BUBBLE, ROW_META };
enum { BUBBLE_SENDER, BUBBLE_TEXT };

static int padH() { return theme::space(4); }
static int padV() { return theme::space(2); }
static int gap() { return theme::space(3); }
static int lineH(Type t) { return lv_font_get_line_height(theme::font(t)); }
static int dividerH() { return lineH(Type::Caption) + theme::space(4); }
static int metaH() { return lineH(Type::Caption) + theme::space(0); }

static uint32_t stampOf(const MessageView& m) { return m.localTime ? m.localTime : m.senderTime; }

static bool showsSender(const MessageView& m) {
  return !m.outbound && m.senderName != nullptr && m.senderName[0] != '\0';
}

lv_obj_t* ThreadScreen::build(MessagesService* messages, AppServices* app, Nav* nav, const ConvoKey& key,
                              const char* fallbackName) {
  _svc = messages;
  _app = app;
  _nav = nav;
  _key = key;
  _measured = 0;
  _unseenBelow = false;

  ChatRow row;
  bool found = _svc != nullptr && findChat(*_svc, _key, row);
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, found ? row.name : fallbackName ? fallbackName : "Chat", backClicked, this);
  headerAction(h, theme::Icon::Settings, settingsClicked, this);

  lv_obj_t* list = _list.create(scr, lineH(Type::Body) + 2 * padV() + metaH() + gap(), this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::SIDE_PAD, 0);
  lv_obj_add_event_cb(list, scrolled, LV_EVENT_SCROLL, this);
  lv_obj_add_event_cb(list, listResized, LV_EVENT_SIZE_CHANGED, this);

  lv_obj_t* bar = box(scr);
  lv_obj_add_style(bar, theme::style(Style::BarBottom), 0);
  lv_obj_set_size(bar, LV_PCT(100), BAR_H);
  lv_obj_set_style_pad_hor(bar, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_ver(bar, theme::space(2), 0);
  lv_obj_set_style_pad_column(bar, theme::space(3), 0);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_t* write = button(bar, writeClicked, this);
  lv_obj_add_style(write, theme::style(Style::Inset), 0);
  lv_obj_set_height(write, LV_PCT(100));
  lv_obj_set_flex_grow(write, 1);
  lv_obj_set_style_pad_hor(write, theme::space(4), 0);
  lv_obj_align(label(write, Type::Body, Token::TextDim, "Write a message"), LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_t* quick = button(bar, quickClicked, this);
  lv_obj_add_style(quick, theme::style(Style::Inset), 0);
  lv_obj_set_size(quick, BAR_H - theme::space(4), LV_PCT(100));
  lv_obj_center(iconLabel(quick, theme::Icon::Zap, 18, Token::Text));

  _jump = button(scr, jumpClicked, this);
  lv_obj_add_flag(_jump, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_HIDDEN));
  lv_obj_set_size(_jump, JUMP, JUMP);
  lv_obj_set_style_radius(_jump, LV_RADIUS_CIRCLE, 0);
  lv_obj_align(_jump, LV_ALIGN_BOTTOM_RIGHT, -theme::SIDE_PAD, -(BAR_H + theme::space(3)));
  lv_obj_center(iconLabel(_jump, theme::Icon::ChevronDown, 18, Token::Text));

  // The divider marks what was unread on arrival, so find it before opening
  // the chat clears the count.
  int n = _svc ? _svc->messageCount(_key) : 0;
  _divider = found ? firstUnreadIndex(*_svc, _key, row.unread, n) : -1;
  if (_svc) _svc->setActiveConvo(_key);
  remeasure();
  // Rows are placed from the list's width, so lay it out before the first fill.
  lv_obj_update_layout(scr);
  _list.setCount(_measured);
  if (_divider >= 0 && _svc->getMessagesConfig().openAtUnread) {
    _list.scrollToIndex(_divider, false, false);
    // Opening at the unread run leaves the newest below: still unread until seen.
    _unseenBelow = !_list.atBottom();
  } else {
    _list.scrollToEnd(false);
  }
  updateJump();

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  lv_subject_add_observer_obj(state::messagesChanged(), changed, scr, this);
  return scr;
}

int ThreadScreen::textWidth() const {
  int w = lv_display_get_horizontal_resolution(nullptr) - 2 * theme::SIDE_PAD;
  return w * 4 / 5 - 2 * padH();
}

void ThreadScreen::measure(int i, const MessageView& m) {
  if (i >= MAX) return;
  char text[TEXT_CAP];
  formatMentions(m.text ? m.text : "", text, sizeof(text));
  lv_point_t size;
  lv_text_get_size(&size, text, theme::font(Type::Body), 0, 0, textWidth(), LV_TEXT_FLAG_NONE);
  int w = size.x;
  int h = size.y + 2 * padV();
  if (showsSender(m)) {
    lv_point_t s;
    lv_text_get_size(&s, m.senderName, theme::font(Type::Caption), 0, 0, textWidth(), LV_TEXT_FLAG_NONE);
    if (s.x > w) w = s.x;
    h += lineH(Type::Caption);
  }
  _bubbleW[i] = (int16_t)(w + 2 * padH());
  _bubbleH[i] = (int16_t)h;
  _itemH[i] = (int16_t)((i == _divider ? dividerH() : 0) + h + metaH() + gap());
}

void ThreadScreen::measured(void* ctx, int index, const MessageView& m) {
  ((ThreadScreen*)ctx)->measure(index, m);
}

void ThreadScreen::noteEnds() {
  MessageView m;
  _firstStamp = _measured > 0 && _svc->getMessage(_key, 0, m) ? stampOf(m) : 0;
  _newestStamp = _measured > 0 && _svc->getMessage(_key, _measured - 1, m) ? stampOf(m) : 0;
}

// One sequential pass over the chat's log.
void ThreadScreen::remeasure() {
  _measured = 0;
  _firstStamp = _newestStamp = 0;
  if (_svc == nullptr) return;
  int n = _svc->messageCount(_key);
  _svc->forEachMessage(_key, measured, this);
  _measured = n < MAX ? n : MAX;
  noteEnds();
}

// Where the newest message we had now sits, -1 if it is gone.
int ThreadScreen::findNewest(int n) const {
  MessageView m;
  for (int i = n - 1; i >= 0 && i >= n - MAX; i--)
    if (_svc->getMessage(_key, i, m) && stampOf(m) == _newestStamp) return i;
  return -1;
}

// A full chat drops its oldest messages in a batch when a new one arrives, so
// arrivals are found by where the old newest message went, not by the count.
void ThreadScreen::refresh() {
  if (_svc == nullptr) return;
  int n = _svc->messageCount(_key);
  if (n > MAX) n = MAX;
  MessageView m;
  uint32_t first = n > 0 && _svc->getMessage(_key, 0, m) ? stampOf(m) : 0;
  bool atBottom = _list.atBottom();
  int was = findNewest(n);
  int dropped = was >= 0 ? (_measured - 1) - was : -1;
  int arrived = was >= 0 ? n - 1 - was : 0;
  int32_t droppedH = 0;
  if (first == _firstStamp && n >= _measured) {
    // Only appended.
  } else if (dropped > 0 && first != _firstStamp && arrived >= 0) {
    // Oldest dropped: shift the cache rather than re-wrap everything.
    for (int i = 0; i < dropped; i++) droppedH += _itemH[i];
    int keep = _measured - dropped;
    memmove(_itemH, _itemH + dropped, keep * sizeof(_itemH[0]));
    memmove(_bubbleW, _bubbleW + dropped, keep * sizeof(_bubbleW[0]));
    memmove(_bubbleH, _bubbleH + dropped, keep * sizeof(_bubbleH[0]));
    _measured = keep;
    _divider = _divider >= dropped ? _divider - dropped : -1;
    if (_actionIndex >= 0) _actionIndex = _actionIndex >= dropped ? _actionIndex - dropped : -1;
  } else {
    // A message deleted from the middle: indices after it moved.
    remeasure();
    arrived = 0;
  }
  for (int i = _measured; i < n; i++)
    if (_svc->getMessage(_key, i, m)) measure(i, m);
  _measured = n;
  noteEnds();
  _list.setCount(_measured);
  // Keep what the reader is looking at in place when the top was cut away.
  if (droppedH > 0 && !atBottom) _list.scrollBy(-droppedH);
  if (arrived > 0) {
    bool mine = _svc->getMessage(_key, _measured - 1, m) && m.outbound;
    // Our own send always shows; someone else's waits behind the jump button
    // when the reader is scrolled up.
    if (atBottom || mine) _list.scrollToEnd(true);
    else _unseenBelow = true;
  }
  updateJump();
}

void ThreadScreen::updateJump() {
  if (_list.atBottom()) {
    _unseenBelow = false;
    fadeShow(_jump, false);
    return;
  }
  fadeShow(_jump, true);
  // Unseen messages turn the button accent.
  if (_unseenBelow) lv_obj_add_style(_jump, theme::style(Style::AccentButton), 0);
  else lv_obj_remove_style(_jump, theme::style(Style::AccentButton), 0);
}

lv_obj_t* ThreadScreen::makeRow(lv_obj_t* parent) {
  lv_obj_t* row = box(parent);
  lv_obj_t* div = label(row, Type::Caption, Token::Accent, "New messages");
  lv_obj_set_width(div, LV_PCT(100));
  lv_obj_set_style_text_align(div, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_y(div, theme::space(1));

  lv_obj_t* bubble = box(row);
  lv_obj_add_flag(bubble, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(bubble, longPressed, LV_EVENT_LONG_PRESSED, this);
  label(bubble, Type::Caption, Token::Accent, "");
  lv_obj_t* text = label(bubble, Type::Body, Token::Text, "");
  lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_WRAP);

  label(row, Type::Caption, Token::TextDim, "");
  return row;
}

bool ThreadScreen::fillRow(lv_obj_t* row, int i) {
  MessageView m;
  if (_svc == nullptr || i >= _measured || !_svc->getMessage(_key, i, m)) return false;
  int full = lv_obj_get_content_width(lv_obj_get_parent(row));
  int top = 0;

  lv_obj_t* div = lv_obj_get_child(row, ROW_DIVIDER);
  if (i == _divider) {
    lv_obj_remove_flag(div, LV_OBJ_FLAG_HIDDEN);
    top = dividerH();
  } else {
    lv_obj_add_flag(div, LV_OBJ_FLAG_HIDDEN);
  }

  lv_obj_t* bubble = lv_obj_get_child(row, ROW_BUBBLE);
  int bw = _bubbleW[i], bh = _bubbleH[i];
  lv_obj_set_size(bubble, bw, bh);
  lv_obj_set_pos(bubble, m.outbound ? full - bw : 0, top);
  // Swap the bubble look only when the side changes: restyling costs a relayout.
  bool wasOut = lv_obj_get_user_data(bubble) != nullptr;
  if (lv_obj_get_style_bg_opa(bubble, LV_PART_MAIN) == LV_OPA_TRANSP || wasOut != m.outbound) {
    lv_obj_remove_style(bubble, theme::style(Style::BubbleIn), 0);
    lv_obj_remove_style(bubble, theme::style(Style::BubbleOut), 0);
    lv_obj_add_style(bubble, theme::style(m.outbound ? Style::BubbleOut : Style::BubbleIn), 0);
    lv_obj_set_user_data(bubble, m.outbound ? (void*)1 : nullptr);
    setColor(lv_obj_get_child(bubble, BUBBLE_TEXT), m.outbound ? Token::OnAccent : Token::Text);
  }

  lv_obj_t* sender = lv_obj_get_child(bubble, BUBBLE_SENDER);
  int textY = padV();
  if (showsSender(m)) {
    lv_obj_remove_flag(sender, LV_OBJ_FLAG_HIDDEN);
    setText(sender, m.senderName);
    lv_obj_set_pos(sender, padH(), padV());
    textY += lineH(Type::Caption);
  } else {
    lv_obj_add_flag(sender, LV_OBJ_FLAG_HIDDEN);
  }
  char buf[TEXT_CAP];
  formatMentions(m.text ? m.text : "", buf, sizeof(buf));
  lv_obj_t* text = lv_obj_get_child(bubble, BUBBLE_TEXT);
  lv_obj_set_width(text, bw - 2 * padH());
  lv_obj_set_pos(text, padH(), textY);
  setText(text, buf);

  char stamp[24], status[24];
  stamp[0] = '\0';
  uint32_t now = _app ? _app->epochSeconds() : 0;
  uint32_t t = m.localTime ? m.localTime : m.senderTime;
  if (now != 0 && t != 0) formatStamp(stamp, sizeof(stamp), t, now, _app->tzOffsetMinutes(), _app->timeFormat12h());
  if (m.outbound) {
    messageStatusText(m, status, sizeof(status));
    snprintf(buf, sizeof(buf), stamp[0] ? "%s  %s" : "%s%s", stamp, status);
  } else {
    snprintf(buf, sizeof(buf), "%s", stamp);
  }
  lv_obj_t* meta = lv_obj_get_child(row, ROW_META);
  setText(meta, buf);
  lv_obj_set_width(meta, full);
  lv_obj_set_style_text_align(meta, m.outbound ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
  lv_obj_set_y(meta, top + bh + theme::space(0));
  return true;
}

void ThreadScreen::changed(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  ThreadScreen* self = (ThreadScreen*)lv_observer_get_user_data(o);
  if (self->_screen == lv_observer_get_target_obj(o)) self->refresh();
}

// A rotation re-wraps every bubble to the new width, and reading at the
// bottom stays at the bottom. Layout sets the list's width and height in
// separate steps, each with its own event, and the rows are only placed after
// both, so "at the bottom" is judged once against the size before the first
// event and the scroll waits for a timer, after layout.
void ThreadScreen::listResized(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  const lv_area_t* was = (const lv_area_t*)lv_event_get_param(e);
  lv_obj_t* list = (lv_obj_t*)lv_event_get_target(e);
  if (self->_screen != lv_obj_get_screen(list) || was == nullptr) return;
  if (!self->_pinPending) {
    self->_pinPending = true;
    self->_pinBottom = lv_obj_get_scroll_bottom(list) + (lv_obj_get_height(list) - lv_area_get_height(was)) <= 2;
    lv_timer_t* t = lv_timer_create(pinAfterResize, 0, self);
    lv_timer_set_repeat_count(t, 1);
  }
  if (lv_area_get_width(was) != lv_obj_get_width(list)) {
    self->remeasure();
    self->_list.setCount(self->_measured);
  }
}

void ThreadScreen::pinAfterResize(lv_timer_t* t) {
  ThreadScreen* self = (ThreadScreen*)lv_timer_get_user_data(t);
  self->_pinPending = false;
  if (self->_screen == nullptr) return;
  if (self->_pinBottom) self->_list.scrollToEnd(false);
  self->updateJump();
}

void ThreadScreen::scrolled(lv_event_t* e) { ((ThreadScreen*)lv_event_get_user_data(e))->updateJump(); }

// Leaving with something still unseen below keeps the chat unread, as on mono.
void ThreadScreen::deleted(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  if (self->_svc != nullptr) {
    self->_svc->clearActiveConvo();
    if (self->_unseenBelow) self->_svc->markUnread(self->_key);
  }
  self->_screen = nullptr;
  self->_pinPending = false;
  self->_pinBottom = false;
}

void ThreadScreen::backClicked(lv_event_t* e) { ((ThreadScreen*)lv_event_get_user_data(e))->_nav->back(); }

void ThreadScreen::settingsClicked(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  self->_nav->openChatSettings(self->_key);
}

void ThreadScreen::writeClicked(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  self->_nav->openCompose(self->_key, "");
}

void ThreadScreen::jumpClicked(lv_event_t* e) { ((ThreadScreen*)lv_event_get_user_data(e))->_list.scrollToEnd(true); }

void ThreadScreen::quickClicked(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  QuickReplyStore& qr = quickReplyStore();
  if (qr.count() == 0) {
    self->_nav->alert("No quick replies", "Add them in Settings.");
    return;
  }
  static const char* rows[QuickReplyStore::MAX_ITEMS];
  for (int i = 0; i < qr.count(); i++) rows[i] = qr.text(i);
  self->_nav->openSheet(rows, qr.count(), quickPicked, self);
}

void ThreadScreen::quickPicked(void* ctx, int row) {
  ThreadScreen* self = (ThreadScreen*)ctx;
  const char* text = quickReplyStore().text(row);
  if (self->_svc == nullptr || text[0] == '\0') return;
  if (!self->_svc->sendText(self->_key, text)) self->_nav->alert("Not sent", "The message could not be queued.");
}

void ThreadScreen::longPressed(lv_event_t* e) {
  ThreadScreen* self = (ThreadScreen*)lv_event_get_user_data(e);
  int i = self->_list.indexOf((lv_obj_t*)lv_event_get_current_target(e));
  MessageView m;
  if (i < 0 || self->_svc == nullptr || !self->_svc->getMessage(self->_key, i, m)) return;
  self->_actionIndex = i;
  self->_actions = MsgActions::forMessage(m);
  int n = self->_actions.count();
  for (int k = 0; k < n; k++) self->_actionLabels[k] = self->_actions.label(k);
  self->_nav->openSheet(self->_actionLabels, n, actionPicked, self);
}

void ThreadScreen::actionPicked(void* ctx, int row) { ((ThreadScreen*)ctx)->onAction(row); }

void ThreadScreen::onAction(int row) {
  MessageView m;
  if (_svc == nullptr || !_svc->getMessage(_key, _actionIndex, m)) return;
  switch (_actions.at(row)) {
    case MsgActions::Reply: {
      char seed[48];
      replySeed(_key, m, seed, sizeof(seed));
      _nav->openCompose(_key, seed);
      break;
    }
    case MsgActions::Resend: {
      char body[MAX_TEXT + 1];
      snprintf(body, sizeof(body), "%s", m.text ? m.text : "");
      if (body[0] == '\0' || !_svc->sendText(_key, body)) _nav->alert("Not sent", "The message could not be queued.");
      break;
    }
    case MsgActions::Delete:
      _nav->confirm("Delete message?", "It is removed from this device only.", "Delete", deleteConfirmed, this);
      break;
    case MsgActions::Path:
      _nav->openPath(_key, _actionIndex);
      break;
  }
}

void ThreadScreen::deleteConfirmed(void* ctx) {
  ThreadScreen* self = (ThreadScreen*)ctx;
  if (self->_svc == nullptr || self->_screen == nullptr || self->_actionIndex < 0) return;
  self->_svc->deleteMessage(self->_key, self->_actionIndex);
  self->refresh();
}

}  // namespace touch
}  // namespace mishmesh

#endif
