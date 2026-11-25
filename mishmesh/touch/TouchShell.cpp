#ifdef MISHMESH_TOUCH_UI

#include "TouchShell.h"
#include "State.h"
#include "Theme.h"
#include "Ui.h"
#include <Arduino.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/StatusIndicators.h>
#include <mishmesh/sound/SoundEngine.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const uint32_t SPLASH_MS = 800;
static const uint32_t BANNER_MS = 4000;
static const uint32_t BANNER_SLIDE_MS = 180;
static const uint32_t MODAL_FADE_MS = 120;
static const uint32_t SLIDE_MS = 220;
static const int QUICK_H = 40;
static const int MAX_INDICATORS = 8;

bool TouchShell::begin(lgfx::LGFX_Device* dev, DisplayDriver* panel, const AppletContext& ctx,
                       uint32_t autoOffMs, uint32_t wakeHomeMs, int backPin) {
  if (!lvPortBegin(dev, dev->width(), dev->height())) return false;
  theme::begin(lv_display_get_default());
  state::begin();
  _panel = panel;
  _app = ctx.app;
  _messages = ctx.messages;
  _sound = ctx.sound;
  _autoOffMs = autoOffMs;
  _wakeHomeMs = wakeHomeMs;
  _backPin = backPin;

  // Back is a one-key keypad. LVGL sends its ESC as LV_EVENT_CANCEL to the
  // focused object: the modal, else the banner, else the screen.
  _keys = lv_group_create();
  if (_backPin >= 0) {
    pinMode(_backPin, INPUT_PULLUP);
    lv_indev_t* back = lv_indev_create();
    lv_indev_set_type(back, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(back, readBack);
    lv_indev_set_user_data(back, this);
    lv_indev_set_group(back, _keys);
  }
  lv_timer_create(stateTick, 1000, this);
  refreshState();
  _lastInputMs = _wokeAt = millis();
  showSplash();
  return true;
}

void TouchShell::loop(uint32_t nowMs) {
#ifdef MISHMESH_FRAME_PROFILE
  pollDevSerial();
#endif
  if (!_on) return;
  // LVGL counts touches and Back; a user wake reports itself.
  uint32_t idle = lv_display_get_inactive_time(nullptr);
  if (idle < nowMs - _lastInputMs) _lastInputMs = nowMs - idle;
  // A wake for a message or alert restarts the auto-off timer but is not
  // input: the unread reminder keys on real presses.
  uint32_t quiet = nowMs - _lastInputMs;
  if (nowMs - _wokeAt < quiet) quiet = nowMs - _wokeAt;
  if (_autoOffMs > 0 && quiet >= _autoOffMs) {
    sleep(nowMs);
    return;
  }
  lvPortLoop();
}

void TouchShell::sleep(uint32_t nowMs) {
  if (!_on) return;
  lvPortSetActive(false);
  _panel->turnOff();
  _on = false;
  _sleptAt = nowMs;
}

void TouchShell::wake(uint32_t nowMs, bool user) {
  if (_on) return;
  if (user && _wakeHomeMs > 0 && nowMs - _sleptAt >= _wakeHomeMs && _depth > 1) goHome();
  // LVGL timers stood still while asleep: catch up before the first frame.
  refreshState();
  _panel->turnOn();
  lvPortSetActive(true);
  _on = true;
  _wokeAt = nowMs;
  if (user) {
    _lastInputMs = nowMs;
    lv_display_trigger_activity(nullptr);
  }
}

void TouchShell::wakeDisplay() { wake(millis(), false); }
void TouchShell::userWake(uint32_t nowMs) { wake(nowMs, true); }
void TouchShell::requestRender() { refreshState(); }

void TouchShell::refreshState() {
  bool muted = _sound != nullptr && _sound->volume() == sound::VolumeLevel::Mute;
  state::update(_app, _messages, muted);
}

void TouchShell::stateTick(lv_timer_t* t) { ((TouchShell*)lv_timer_get_user_data(t))->refreshState(); }

// Back is a plain active-low button. It never wakes the panel (LVGL does not
// read input while asleep); the Wake button and incoming messages do that.
// The indev read period debounces it.
void TouchShell::readBack(lv_indev_t* indev, lv_indev_data_t* data) {
  TouchShell* self = (TouchShell*)lv_indev_get_user_data(indev);
  data->key = LV_KEY_ESC;
  data->state = digitalRead(self->_backPin) == LOW ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void TouchShell::focusTop() {
  lv_obj_t* top = _modal ? _modal : _banner ? _banner : _screen;
  if (top != nullptr) lv_group_focus_obj(top);
}

void TouchShell::showSplash() {
  lv_obj_t* scr = newScreen();
  lv_obj_t* b = box(scr);
  lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(b, theme::space(1), 0);
  lv_obj_center(b);
  label(b, Type::Title, Token::Text, "MeshCore");
  label(b, Type::Small, Token::TextDim, "mishmesh");
  lv_screen_load(scr);
  _depth = 1;
  _stack[0] = ScreenId::Home;
  show(ScreenId::Home, LV_SCREEN_LOAD_ANIM_FADE_IN, SPLASH_MS);
}

void TouchShell::push(ScreenId id) {
  if (_depth >= MAX_DEPTH) return;
  _stack[_depth++] = id;
  show(id, LV_SCREEN_LOAD_ANIM_MOVE_LEFT);
}

void TouchShell::pop() {
  if (_depth <= 1) return;
  _depth--;
  show(_stack[_depth - 1], LV_SCREEN_LOAD_ANIM_MOVE_RIGHT);
}

void TouchShell::goHome() {
  _depth = 1;
  show(ScreenId::Home, LV_SCREEN_LOAD_ANIM_NONE);
}

void TouchShell::show(ScreenId id, lv_screen_load_anim_t anim, uint32_t delay) {
  lv_obj_t* scr = nullptr;
  switch (id) {
    case ScreenId::Home: scr = buildHome(); break;
    case ScreenId::Chats: scr = _chats.build(_messages, _app, chatOpened, backFromScreen, this); break;
    case ScreenId::Thread: scr = buildThread(); break;
  }
  load(scr, anim, delay);
}

void TouchShell::load(lv_obj_t* scr, lv_screen_load_anim_t anim, uint32_t delay) {
  _screen = scr;
  lv_group_add_obj(_keys, scr);
  lv_obj_add_event_cb(scr, screenBack, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(scr, screenDeleted, LV_EVENT_DELETE, this);
  focusTop();
  uint32_t time = anim == LV_SCREEN_LOAD_ANIM_NONE ? 0 : SLIDE_MS;
  lv_screen_load_anim(scr, anim, time, delay, true);
}

void TouchShell::screenBack(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->pop(); }

void TouchShell::screenDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  // A newer screen is usually up already while this one slides out.
  if (self->_screen == lv_event_get_target(e)) self->_screen = nullptr;
}

void TouchShell::indicatorsChanged(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  static const theme::Icon ICON[] = {theme::Icon::VolumeOff, theme::Icon::Satellite, theme::Icon::Bluetooth,
                                     theme::Icon::Repeater, theme::Icon::Alarm, theme::Icon::Timer,
                                     theme::Icon::Pomodoro, theme::Icon::Stopwatch};
  lv_obj_t* holder = lv_observer_get_target_obj(o);
  IndicatorState ind[MAX_INDICATORS];
  int n = state::indicators(ind, MAX_INDICATORS);
  lv_obj_clean(holder);
  for (int i = 0; i < n; i++) {
    theme::Icon icon = ICON[(int)ind[i].what];
    if (ind[i].what == Indicator::Bluetooth && ind[i].emphasised) icon = theme::Icon::BluetoothConnected;
    iconLabel(holder, icon, 14, ind[i].emphasised ? Token::Accent : Token::TextDim);
  }
}

lv_obj_t* TouchShell::buildHome() {
  lv_obj_t* scr = newScreen();
  lv_obj_set_style_pad_hor(scr, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_top(scr, theme::space(3), 0);
  lv_obj_set_style_pad_bottom(scr, theme::space(4), 0);
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(scr, theme::space(2), 0);

  lv_obj_t* bar = box(scr);
  lv_obj_set_size(bar, LV_PCT(100), theme::STATUS_BAR_H);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(bar, theme::space(2), 0);
  lv_obj_t* name = label(bar, Type::Caption, Token::TextDim, _app ? _app->nodeName() : "");
  lv_obj_set_flex_grow(name, 1);
  lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(name, lv_font_get_line_height(theme::font(Type::Caption)));
  lv_obj_t* icons = box(bar);
  lv_obj_set_size(icons, LV_SIZE_CONTENT, LV_PCT(100));
  lv_obj_set_flex_flow(icons, LV_FLEX_FLOW_ROW_REVERSE);
  lv_obj_set_flex_align(icons, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(icons, theme::space(2), 0);
  // Rebuilt only when the set changes, not every second.
  lv_subject_add_observer_obj(state::indicatorsChanged(), indicatorsChanged, icons, this);
  lv_label_bind_text(label(bar, Type::Caption, Token::TextDim, ""), state::battery(), nullptr);

  lv_obj_t* clock = label(scr, Type::Display, Token::Text, "");
  // Digits have no descenders: drop the space the font keeps below them.
  lv_obj_set_height(clock, lv_font_get_line_height(theme::font(Type::Display)) - theme::font(Type::Display)->base_line);
  lv_obj_set_style_margin_top(clock, theme::space(3), 0);
  lv_label_bind_text(clock, state::clock(), nullptr);
  lv_label_bind_text(label(scr, Type::Small, Token::TextDim, ""), state::date(), nullptr);

  lv_obj_t* unread = tappableCard(scr, openChats, this);
  lv_obj_set_size(unread, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_margin_top(unread, theme::space(5), 0);
  lv_obj_set_style_pad_hor(unread, theme::space(4), 0);
  lv_obj_set_style_pad_ver(unread, theme::space(4), 0);
  lv_obj_set_style_pad_row(unread, theme::space(0), 0);
  lv_obj_set_flex_flow(unread, LV_FLEX_FLOW_COLUMN);
  lv_label_bind_text(label(unread, Type::BodyStrong, Token::Text, ""), state::unreadTitle(), nullptr);
  lv_obj_t* preview = label(unread, Type::Small, Token::TextDim, "");
  oneLine(preview);
  lv_label_bind_text(preview, state::unreadPreview(), nullptr);

  lv_obj_t* spacer = box(scr);
  lv_obj_set_flex_grow(spacer, 1);
  lv_obj_set_width(spacer, LV_PCT(100));

  lv_obj_t* row = box(scr);
  lv_obj_set_size(row, LV_PCT(100), QUICK_H);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, theme::space(3), 0);
  static const theme::Icon QUICK[] = {theme::Icon::Chat, theme::Icon::User, theme::Icon::Pin, theme::Icon::Grid};
  for (int i = 0; i < 4; i++) {
    lv_event_cb_t onClick = i == 0 ? openChats : nullptr;   // the others arrive with their slices
#ifdef MISHMESH_FRAME_PROFILE
    if (i == 3) onClick = testListClicked;   // dev builds: a 64-chat list to try scrolling on
#endif
    lv_obj_t* b = button(row, onClick, this);
    lv_obj_set_height(b, LV_PCT(100));
    lv_obj_set_flex_grow(b, 1);
    lv_obj_center(iconLabel(b, QUICK[i], 18, onClick ? Token::Text : Token::TextDim));
  }
  return scr;
}

void TouchShell::openChats(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->push(ScreenId::Chats);
}

void TouchShell::chatOpened(void* self, const ConvoKey& key) {
  TouchShell* shell = (TouchShell*)self;
  shell->_threadKey = key;
  shell->push(ScreenId::Thread);
}

void TouchShell::backFromScreen(void* self) { ((TouchShell*)self)->pop(); }

void TouchShell::backClicked(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->pop(); }

lv_obj_t* TouchShell::buildThread() {
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  ChatRow row;
  bool found = _messages != nullptr && findChat(*_messages, _threadKey, row);
  header(scr, found ? row.name : "Chat", backClicked, this);
  lv_obj_t* body = box(scr);
  lv_obj_set_width(body, LV_PCT(100));
  lv_obj_set_flex_grow(body, 1);
  lv_obj_center(label(body, Type::Small, Token::TextDim, "Messages come in the next update"));
  return scr;
}

void TouchShell::showMessageAlert(const ConvoKey& c, MsgAlert how) {
  if (how == MsgAlert::WakeAndBanner) wake(millis(), false);
  refreshState();
  if (how == MsgAlert::Bubble || _messages == nullptr) return;

  ChatRow row;
  bool found = findChat(*_messages, c, row);
  char preview[PREVIEW_LEN];
  formatMentions(found ? row.preview : "", preview, sizeof(preview));

  closeBanner();
  int w = lv_display_get_horizontal_resolution(nullptr);
  _banner = card(lv_layer_top());
  lv_obj_set_size(_banner, w - 2 * theme::space(3), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(_banner, theme::space(4), 0);
  lv_obj_set_flex_flow(_banner, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(_banner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(_banner, bannerClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_banner, bannerClicked, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_banner, bannerDeleted, LV_EVENT_DELETE, this);
  label(_banner, Type::BodyStrong, Token::Text, found ? row.name : "New message");
  oneLine(label(_banner, Type::Small, Token::TextDim, preview));
  lv_obj_align(_banner, LV_ALIGN_TOP_MID, 0, theme::space(3));
  lv_group_add_obj(_keys, _banner);
  focusTop();

  // Slides in, waits, slides back out and deletes itself. Deleting the
  // banner early (tap, Back, a newer banner) cancels both.
  int32_t hidden = -theme::HEADER_H * 2;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _banner);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_values(&a, hidden, theme::space(3));
  lv_anim_set_duration(&a, BANNER_SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
  lv_anim_set_values(&a, theme::space(3), hidden);
  lv_anim_set_delay(&a, BANNER_SLIDE_MS + BANNER_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
}

void TouchShell::closeBanner() {
  if (_banner != nullptr) lv_obj_delete(_banner);
}

void TouchShell::bannerClicked(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->closeBanner();
}

void TouchShell::bannerDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->_banner != lv_event_get_target(e)) return;
  self->_banner = nullptr;
  self->focusTop();
}

void TouchShell::showClockAlert(ClockEvent ev) {
  static const char* const TITLES[] = {"", "Timer done", "Alarm", "Break time", "Back to focus", "Session done"};
  wake(millis(), false);
  showModal(TITLES[(int)ev < 6 ? (int)ev : 0], "", ev);
}

void TouchShell::showContactsFull(uint16_t used, uint16_t max) {
  char body[48];
  snprintf(body, sizeof(body), "%u of %u used. New contacts are not added.", (unsigned)used, (unsigned)max);
  wake(millis(), false);
  showModal("Contacts full", body, ClockEvent::None);
}

void TouchShell::showModal(const char* title, const char* body, ClockEvent clock) {
  closeModal();
  _modalClock = clock;
  _modal = scrim();

  lv_obj_t* c = card(_modal);
  lv_obj_set_size(c, LV_PCT(75), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(c, theme::space(6), 0);
  lv_obj_set_style_pad_row(c, theme::space(3), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_center(c);
  label(c, Type::Title, Token::Text, title);
  if (body[0] != '\0') {
    lv_obj_t* b = label(c, Type::Small, Token::TextDim, body);
    lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(b, LV_PCT(100));
  }
  lv_obj_set_size(accentButton(c, "Dismiss", modalDismiss, this), LV_PCT(100), QUICK_H);
  lv_obj_add_event_cb(_modal, modalDismiss, LV_EVENT_CANCEL, this);
  lv_group_add_obj(_keys, _modal);
  focusTop();
  lv_obj_fade_in(_modal, MODAL_FADE_MS, 0);
}

// The modal stops being the modal at once and fades out on its own. Its scrim
// keeps swallowing touches until it is gone.
void TouchShell::closeModal() {
  if (_modal == nullptr) return;
  if (_modalClock != ClockEvent::None) clockService().acknowledge();
  _modalClock = ClockEvent::None;
  lv_obj_t* m = _modal;
  _modal = nullptr;
  lv_group_remove_obj(m);
  lv_obj_fade_out(m, MODAL_FADE_MS, 0);
  lv_obj_delete_delayed(m, MODAL_FADE_MS);
  focusTop();
}

void TouchShell::modalDismiss(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->closeModal();
}

#ifdef MISHMESH_FRAME_PROFILE
// Dev builds only, and never with the USB companion env: these share Serial
// with the app link.
//   SOAK    open/close Chats, banners and alerts; report the LVGL pool
//   FLING   scroll the open Chats list to the end and back
//   SHOT    dump the last frame; LAYOUT  coordinates of the screen's children
//   BANNER, MODAL  show one, to look at
static void settle(uint32_t ms);

// 64 synthetic chats, so list scrolling can be measured on any node.
struct FakeChats : MessagesService {
  mutable char name[24], preview[40];
  int convoCount() const override { return MAX_CONVOS; }
  bool getConvo(int i, ConvoView& out) const override {
    if (i < 0 || i >= MAX_CONVOS) return false;
    snprintf(name, sizeof(name), i % 3 ? "Contact %d" : "#channel%d", i);
    snprintf(preview, sizeof(preview), "Message preview text for row %d", i);
    out.key = channelKey((uint8_t)i);
    out.isChannel = i % 3 == 0;
    out.name = name;
    out.preview = preview;
    out.lastTime = 1795000000u - i * 600u;
    out.unread = i % 4 == 0 ? (uint16_t)i : 0;
    out.notifyUnread = out.unread;
    return true;
  }
  uint16_t totalUnread() const override { return 0; }
  int messageCount(const ConvoKey&) const override { return 0; }
  bool getMessage(const ConvoKey&, int, MessageView&) const override { return false; }
  void setActiveConvo(const ConvoKey&) override {}
  void clearActiveConvo() override {}
  int repeatCount(const ConvoKey&, int) const override { return 0; }
  bool getRepeat(const ConvoKey&, int, int, RepeatView&) const override { return false; }
  bool resolveHop(const uint8_t*, uint8_t, const char*&, uint8_t&) const override { return false; }
  void deleteMessage(const ConvoKey&, int) override {}
  void clearConvo(const ConvoKey&) override {}
  void deleteConvo(const ConvoKey&) override {}
  void markUnread(const ConvoKey&) override {}
  bool sendText(const ConvoKey&, const char*) override { return false; }
  uint32_t seq() const override { return 1; }
};
static FakeChats s_fakeChats;

void TouchShell::pollDevSerial() {
  static char line[16];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch != '\n' && ch != '\r') {
      if (len < sizeof(line) - 1) line[len++] = ch;
      continue;
    }
    line[len] = '\0';
    len = 0;
    if (strcmp(line, "SOAK") == 0) soak();
    else if (strcmp(line, "FLING") == 0) fling();
#ifdef MISHMESH_LV_PROFILE
    else if (strcmp(line, "PROF") == 0) {
      // Run on the open synthetic list (CHATS64): profiles a scroll frame.
      lv_obj_t* list = lv_obj_get_child(lv_screen_active(), 1);
      settle(300);
      lv_obj_scroll_by(list, 0, -100, LV_ANIM_OFF);
      lv_refr_now(nullptr);
      lv_profiler_builtin_set_enable(true);
      for (int i = 0; i < 2; i++) {
        lv_obj_scroll_by(list, 0, -8, LV_ANIM_OFF);
        lv_refr_now(nullptr);
      }
      lv_profiler_builtin_set_enable(false);
      Serial.println("PROF BEGIN");
      lv_profiler_builtin_flush();
      Serial.println("PROF END");
    }
#endif
    else if (strcmp(line, "CHATS") == 0) push(ScreenId::Chats);
    else if (strcmp(line, "CHATS64") == 0) openTestList();
    else if (strcmp(line, "BACK") == 0) pop();
    else if (strcmp(line, "BANNER") == 0) {
      ChatRow row;
      if (_messages != nullptr && chatRowAt(*_messages, 0, row)) showMessageAlert(row.key, MsgAlert::Banner);
    }
    else if (strcmp(line, "MODAL") == 0) showContactsFull(350, 350);
    else if (strcmp(line, "SHOT") == 0) lvPortDumpFrame(Serial);
    else if (strcmp(line, "LAYOUT") == 0) {
      lv_obj_t* scr = lv_screen_active();
      for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
        lv_area_t a;
        lv_obj_get_coords(lv_obj_get_child(scr, i), &a);
        Serial.printf("LAYOUT %lu %d,%d %d,%d\n", (unsigned long)i, a.x1, a.y1, a.x2, a.y2);
      }
    }
  }
}

// Lets each step finish its animation before the next one starts.
static void settle(uint32_t ms) {
  uint32_t until = millis() + ms;
  while ((int32_t)(until - millis()) > 0) {
    lv_timer_handler();
    delay(5);
  }
}

void TouchShell::openTestList() {
  if (_depth >= MAX_DEPTH) return;
  _stack[_depth++] = ScreenId::Chats;
  load(_chats.build(&s_fakeChats, _app, chatOpened, backFromScreen, this), LV_SCREEN_LOAD_ANIM_MOVE_LEFT);
}

void TouchShell::testListClicked(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->openTestList();
}

void TouchShell::soak() {
  lv_mem_monitor_t before, after;
  settle(300);
  lv_mem_monitor(&before);
  ConvoKey key = {};
  ChatRow row;
  if (_messages != nullptr && chatRowAt(*_messages, 0, row)) key = row.key;
  for (int i = 0; i < 50; i++) {
    push(ScreenId::Chats);
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
  }
  for (int i = 0; i < 20; i++) {
    showMessageAlert(key, MsgAlert::Banner);
    settle(50);
    closeBanner();
  }
  for (int i = 0; i < 10; i++) {
    showModal("Soak", "", ClockEvent::None);
    settle(50);
    closeModal();
  }
  settle(300);
  lv_mem_monitor(&after);
  Serial.printf("SOAK free_before=%u free_after=%u frag=%u%%\n",
                (unsigned)before.free_size, (unsigned)after.free_size, (unsigned)after.frag_pct);
}

void TouchShell::fling() {
  lv_obj_t* scr = lv_screen_active();
  if (lv_obj_get_child_count(scr) < 2) return;
  lv_obj_t* list = lv_obj_get_child(scr, 1);
  lv_obj_update_layout(list);
  Serial.printf("FLING bottom=%ld rows=%lu\n", (long)lv_obj_get_scroll_bottom(list),
                (unsigned long)lv_obj_get_child_count(list));
  // A finger dragging up at ~8 px per 16 ms, through LVGL's input path, then
  // let go so momentum carries on.
  lvPortStatsReset();
  int y = 220;
  for (int i = 0; i < 20; i++, y -= 8) {
    lvPortFakeTouch(true, 160, y);
    settle(16);
  }
  lvPortFakeTouch(false, 160, y);
  settle(1500);
  lvPortStatsPrint("DRAG");
  lvPortStatsReset();
  lv_obj_scroll_by(list, 0, -lv_obj_get_scroll_bottom(list), LV_ANIM_ON);
  settle(1500);
  lv_obj_scroll_to_y(list, 0, LV_ANIM_ON);
  settle(1500);
  lvPortStatsPrint("FLING");
}
#endif

}  // namespace touch
}  // namespace mishmesh

#endif
