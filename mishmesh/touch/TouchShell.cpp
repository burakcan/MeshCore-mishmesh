#ifdef MISHMESH_TOUCH_UI

#include "TouchShell.h"
#include "Theme.h"
#include <Arduino.h>
#include <mishmesh/core/BatteryLevel.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/TimeFormat.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const uint32_t SPLASH_MS = 800;
static const uint32_t BANNER_MS = 4000;
static const uint32_t BACK_POLL_MS = 20;

static TouchShell* s_shell = nullptr;

static lv_obj_t* label(lv_obj_t* parent, Type type, Token color, const char* text) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, theme::font(type), 0);
  lv_obj_set_style_text_color(l, theme::color(color), 0);
  lv_label_set_text(l, text);
  return l;
}

// Setting a label relays out its parents even when the text is the same, so
// the once-a-second home refresh only touches what changed.
static void setText(lv_obj_t* l, const char* text) {
  if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}

static lv_obj_t* iconLabel(lv_obj_t* parent, theme::Icon icon, int px, Token color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, theme::iconFont(px), 0);
  lv_obj_set_style_text_color(l, theme::color(color), 0);
  lv_label_set_text(l, theme::icon(icon));
  return l;
}

// Strips LVGL's default theme (padding, gaps, border, radius, fill) so every
// size on screen comes from the theme.
static void plain(lv_obj_t* o) {
  lv_obj_set_style_pad_all(o, 0, 0);
  lv_obj_set_style_pad_gap(o, 0, 0);
  lv_obj_set_style_border_width(o, 0, 0);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

// A label that stays on one line and ends in "..." when it does not fit.
static void oneLine(lv_obj_t* l) {
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_width(l, LV_PCT(100));
  lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN)));
}

static lv_obj_t* card(lv_obj_t* parent, theme::Radius r) {
  lv_obj_t* c = lv_obj_create(parent);
  plain(c);
  lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(c, theme::color(Token::Surface), 0);
  lv_obj_set_style_border_width(c, 1, 0);
  lv_obj_set_style_border_color(c, theme::color(Token::Line), 0);
  lv_obj_set_style_radius(c, theme::radius(r), 0);
  return c;
}

static lv_obj_t* newScreen() {
  lv_obj_t* scr = lv_obj_create(nullptr);
  plain(scr);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(scr, theme::color(Token::Bg), 0);
  return scr;
}

bool TouchShell::begin(lgfx::LGFX_Device* dev, DisplayDriver* panel, const AppletContext& ctx,
                       uint32_t autoOffMs, uint32_t wakeHomeMs, int backPin) {
  if (!lvPortBegin(dev, 320, 240)) return false;
  s_shell = this;
  _panel = panel;
  _app = ctx.app;
  _messages = ctx.messages;
  _autoOffMs = autoOffMs;
  _wakeHomeMs = wakeHomeMs;
  _backPin = backPin;
  if (_backPin >= 0) pinMode(_backPin, INPUT_PULLUP);
  _lastInputMs = _wokeAt = millis();
  showSplash();
  return true;
}

void TouchShell::loop(uint32_t nowMs) {
  pollBack(nowMs);
#ifdef MISHMESH_FRAME_PROFILE
  pollDevSerial();
#endif
  if (!_on) return;
  // LVGL counts touches; the Back button and a user wake report themselves.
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
  if (user && _wakeHomeMs > 0 && nowMs - _sleptAt >= _wakeHomeMs && !atHome()) showHome();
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

void TouchShell::requestRender() {
  if (atHome()) refreshHome();
}

// Back is a plain active-low button. It never wakes the panel; the Wake
// button and incoming messages do that.
void TouchShell::pollBack(uint32_t nowMs) {
  if (_backPin < 0 || nowMs - _backPolledAt < BACK_POLL_MS) return;
  _backPolledAt = nowMs;
  bool down = digitalRead(_backPin) == LOW;
  if (down && !_backWasDown && _on) {
    lv_display_trigger_activity(nullptr);
    if (_modal != nullptr) closeModal();
    else if (_banner != nullptr) closeBanner();
    else {
      uint32_t key = LV_KEY_ESC;
      lv_obj_send_event(lv_screen_active(), LV_EVENT_KEY, &key);
    }
  }
  _backWasDown = down;
}

void TouchShell::showSplash() {
  lv_obj_t* scr = newScreen();
  lv_obj_t* box = lv_obj_create(scr);
  plain(box);
  lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(box, theme::space(1), 0);
  lv_obj_center(box);
  label(box, Type::Title, Token::Text, "MeshCore");
  label(box, Type::Small, Token::TextDim, "mishmesh");
  lv_screen_load(scr);
  lv_timer_t* t = lv_timer_create(splashDone, SPLASH_MS, this);
  lv_timer_set_repeat_count(t, 1);
}

void TouchShell::splashDone(lv_timer_t* t) {
  ((TouchShell*)lv_timer_get_user_data(t))->showHome();
}

void TouchShell::showHome() {
  lv_obj_t* scr = newScreen();
  lv_obj_set_style_pad_hor(scr, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_top(scr, theme::space(3), 0);
  lv_obj_set_style_pad_bottom(scr, theme::space(4), 0);
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(scr, theme::space(2), 0);

  lv_obj_t* bar = lv_obj_create(scr);
  plain(bar);
  lv_obj_set_size(bar, LV_PCT(100), theme::STATUS_BAR_H);
  lv_obj_t* name = label(bar, Type::Caption, Token::TextDim, _app ? _app->nodeName() : "");
  lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_t* right = lv_obj_create(bar);
  plain(right);
  lv_obj_set_size(right, LV_SIZE_CONTENT, LV_PCT(100));
  lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(right, theme::space(2), 0);
  lv_obj_align(right, LV_ALIGN_RIGHT_MID, 0, 0);
  _bt = iconLabel(right, theme::Icon::BluetoothConnected, 14, Token::Accent);
  _status = label(right, Type::Caption, Token::TextDim, "");

  _clock = label(scr, Type::Display, Token::Text, "");
  // Digits have no descenders: drop the space the font keeps below them.
  lv_obj_set_height(_clock, lv_font_get_line_height(theme::font(Type::Display)) - theme::font(Type::Display)->base_line);
  lv_obj_set_style_margin_top(_clock, theme::space(3), 0);
  _date = label(scr, Type::Small, Token::TextDim, "");

  lv_obj_t* unread = card(scr, theme::Radius::Card);
  lv_obj_set_size(unread, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_margin_top(unread, theme::space(5), 0);
  lv_obj_set_style_pad_hor(unread, theme::space(4), 0);
  lv_obj_set_style_pad_ver(unread, theme::space(4), 0);
  lv_obj_set_style_pad_row(unread, theme::space(0), 0);
  lv_obj_set_flex_flow(unread, LV_FLEX_FLOW_COLUMN);
  _unreadTitle = label(unread, Type::BodyStrong, Token::Text, "");
  _unreadPreview = label(unread, Type::Small, Token::TextDim, "");
  oneLine(_unreadPreview);

  lv_obj_t* spacer = lv_obj_create(scr);
  plain(spacer);
  lv_obj_set_flex_grow(spacer, 1);
  lv_obj_set_width(spacer, LV_PCT(100));

  lv_obj_t* row = lv_obj_create(scr);
  plain(row);
  lv_obj_set_size(row, LV_PCT(100), 40);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, theme::space(3), 0);
  static const theme::Icon QUICK[] = {theme::Icon::Chat, theme::Icon::User, theme::Icon::Pin, theme::Icon::Grid};
  for (theme::Icon ic : QUICK) {
    lv_obj_t* b = card(row, theme::Radius::Button);
    lv_obj_set_height(b, LV_PCT(100));
    lv_obj_set_flex_grow(b, 1);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, theme::color(Token::Line), LV_STATE_PRESSED);
    lv_obj_center(iconLabel(b, ic, 18, Token::Text));
  }

  _home = scr;
  lv_obj_add_event_cb(scr, homeDeleted, LV_EVENT_DELETE, this);
  lv_timer_t* t = lv_timer_create(homeTick, 1000, this);
  lv_obj_set_user_data(scr, t);
  refreshHome();
  lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_FADE_IN, 200, 0, true);
}

void TouchShell::homeTick(lv_timer_t* t) { ((TouchShell*)lv_timer_get_user_data(t))->refreshHome(); }

void TouchShell::homeDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  lv_obj_t* scr = (lv_obj_t*)lv_event_get_target(e);
  lv_timer_delete((lv_timer_t*)lv_obj_get_user_data(scr));
  // A newer home may already be up while this one fades out.
  if (self->_home == scr) self->_home = nullptr;
}

void TouchShell::refreshHome() {
  if (_home == nullptr || _app == nullptr) return;
  char buf[48];
  uint32_t now = _app->epochSeconds();
  if (now == 0) {
    setText(_clock, "--:--");
    setText(_date, "Clock not set");
  } else {
    LocalTime lt = applyTz(now, _app->tzOffsetMinutes());
    formatClock(buf, sizeof(buf), lt, _app->timeFormat12h());
    setText(_clock, buf);
    formatDate(buf, sizeof(buf), lt, (DateFormat)_app->dateFormat());
    setText(_date, buf);
  }

  if (_app->bleConnected()) lv_obj_remove_flag(_bt, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_bt, LV_OBJ_FLAG_HIDDEN);
  snprintf(buf, sizeof(buf), "%d%%", batteryPercent(_app->batteryMillivolts()));
  setText(_status, buf);

  uint16_t unread = _messages ? _messages->totalNotifyUnread() : 0;
  if (unread == 0) {
    setText(_unreadTitle, "No unread messages");
    setText(_unreadPreview, "");
    return;
  }
  snprintf(buf, sizeof(buf), "%u unread", (unsigned)unread);
  setText(_unreadTitle, buf);
  // Chats come newest first, and a ConvoView's name and preview live in
  // buffers the next getConvo() call reuses: take the first unread and stop.
  for (int i = 0; i < _messages->convoCount(); i++) {
    ConvoView v;
    if (_messages->getConvo(i, v) && v.unread > 0) {
      snprintf(buf, sizeof(buf), "%s: %s", v.name, v.preview ? v.preview : "");
      setText(_unreadPreview, buf);
      break;
    }
  }
}

void TouchShell::showMessageAlert(const ConvoKey& c, MsgAlert how) {
  if (how == MsgAlert::WakeAndBanner) wake(millis(), false);
  refreshHome();
  if (how == MsgAlert::Bubble || _messages == nullptr) return;

  ConvoView v = {};
  bool found = false;
  for (int i = 0; i < _messages->convoCount() && !found; i++)
    found = _messages->getConvo(i, v) && v.key.equals(c);

  closeBanner();
  _banner = card(lv_layer_top(), theme::Radius::Card);
  lv_obj_set_size(_banner, 320 - 2 * theme::space(3), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(_banner, theme::space(4), 0);
  lv_obj_set_flex_flow(_banner, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(_banner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(_banner, bannerClicked, LV_EVENT_CLICKED, this);
  label(_banner, Type::BodyStrong, Token::Text, found ? v.name : "New message");
  lv_obj_t* body = label(_banner, Type::Small, Token::TextDim, found && v.preview ? v.preview : "");
  oneLine(body);
  lv_obj_align(_banner, LV_ALIGN_TOP_MID, 0, theme::space(3));

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _banner);
  lv_anim_set_values(&a, -80, theme::space(3));
  lv_anim_set_duration(&a, 180);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_exec_cb(&a, [](void* o, int32_t y) { lv_obj_set_y((lv_obj_t*)o, y); });
  lv_anim_start(&a);

  lv_timer_t* t = lv_timer_create(bannerTimeout, BANNER_MS, this);
  lv_timer_set_repeat_count(t, 1);
  lv_obj_set_user_data(_banner, t);
}

void TouchShell::closeBanner() {
  if (_banner == nullptr) return;
  lv_timer_delete((lv_timer_t*)lv_obj_get_user_data(_banner));
  lv_obj_delete(_banner);
  _banner = nullptr;
}

void TouchShell::bannerTimeout(lv_timer_t* t) {
  TouchShell* self = (TouchShell*)lv_timer_get_user_data(t);
  // The one-shot timer frees itself after this callback.
  lv_obj_set_user_data(self->_banner, nullptr);
  lv_obj_delete(self->_banner);
  self->_banner = nullptr;
}

void TouchShell::bannerClicked(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->closeBanner();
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
  _modal = lv_obj_create(lv_layer_top());
  plain(_modal);
  lv_obj_set_size(_modal, 320, 240);
  lv_obj_set_style_bg_opa(_modal, LV_OPA_60, 0);
  lv_obj_set_style_bg_color(_modal, lv_color_black(), 0);
  lv_obj_add_flag(_modal, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t* c = card(_modal, theme::Radius::Card);
  lv_obj_set_size(c, 240, LV_SIZE_CONTENT);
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
  lv_obj_t* btn = card(c, theme::Radius::Button);
  lv_obj_set_size(btn, LV_PCT(100), 40);
  lv_obj_set_style_bg_color(btn, theme::color(Token::Accent), 0);
  lv_obj_set_style_border_width(btn, 0, 0);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(btn, modalDismiss, LV_EVENT_CLICKED, this);
  lv_obj_center(label(btn, Type::BodyStrong, Token::OnAccent, "Dismiss"));
}

void TouchShell::closeModal() {
  if (_modal == nullptr) return;
  if (_modalClock != ClockEvent::None) clockService().acknowledge();
  _modalClock = ClockEvent::None;
  lv_obj_delete(_modal);
  _modal = nullptr;
}

void TouchShell::modalDismiss(lv_event_t* e) {
  ((TouchShell*)lv_event_get_user_data(e))->closeModal();
}

#ifdef MISHMESH_FRAME_PROFILE
// Dev builds only. "SOAK" rebuilds the home screen many times and reports the
// LVGL pool before and after, to catch leaks in screen setup and teardown.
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
    if (strcmp(line, "SOAK") == 0) soak(200);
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

void TouchShell::soak(int cycles) {
  lv_mem_monitor_t before, after;
  lv_mem_monitor(&before);
  for (int i = 0; i < cycles; i++) {
    showHome();
    lv_timer_handler();
  }
  lv_mem_monitor(&after);
  Serial.printf("SOAK %d free_before=%u free_after=%u frag=%u%%\n", cycles,
                (unsigned)before.free_size, (unsigned)after.free_size, (unsigned)after.frag_pct);
}
#endif

}  // namespace touch
}  // namespace mishmesh

#endif
