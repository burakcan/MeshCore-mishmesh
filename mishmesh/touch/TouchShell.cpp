#ifdef MISHMESH_TOUCH_UI

#include "TouchShell.h"
#include "State.h"
#include "Theme.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <Arduino.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ClockText.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/StatusIndicators.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/SoundEngine.h>
#ifdef MISHMESH_FRAME_PROFILE
#include <esp_heap_caps.h>
#include <mishmesh/core/SdCard.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/core/TimeFormat.h>
#endif

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

static const uint32_t SPLASH_MS = 800;
static const uint32_t BANNER_MS = 4000;
static const uint32_t BANNER_SLIDE_MS = 180;
static const uint32_t MODAL_FADE_MS = 120;
static const uint32_t SLIDE_MS = 220;
static const int MODAL_BTN_H = 40;
static const int DOCK_ICON = 48;
static const int DOCK_GLYPH = 24;
static const int MAX_INDICATORS = 8;
// Nobody reads a lock screen for long: it goes dark sooner than the rest.
static const uint32_t LOCK_IDLE_MS = 10000;
// The upload comes from a phone or laptop, so the panel stays on for it a
// while past the usual auto-off.
static const uint32_t UPLOAD_AWAKE_MS = 300000;

#ifdef MISHMESH_TOUCH_ROTATION
// Two choices: 0 Landscape, 1 Portrait. Portrait is the panel's quarter 3,
// the way up the owner reads it. Old saves (2, 3 from the four-way list) fold
// to the same sense: even is landscape, odd is portrait.
static int orientChoice(int saved) { return saved & 1; }
static bool turnPanel(int choice) { return lvPortSetRotation(orientChoice(choice) ? 3 : 0); }
#endif

bool TouchShell::begin(lgfx::LGFX_Device* dev, DisplayDriver* panel, const AppletContext& ctx,
                       uint32_t autoOffMs, uint32_t wakeHomeMs, int backPin, bool setup) {
  if (!lvPortBegin(dev, dev->width(), dev->height())) return false;
#ifdef MISHMESH_TOUCH_ROTATION
  // Landscape is what the port came up in; a saved turn that cannot be made
  // falls back to it so the setting matches the glass.
  int choice = orientChoice(uiPrefs().rotation());
  if (choice != uiPrefs().rotation()) uiPrefs().setRotation(choice);
  if (!turnPanel(uiPrefs().rotation())) uiPrefs().setRotation(0);
  _rotApplied = uiPrefs().rotation();
#endif
  theme::begin(lv_display_get_default());
  // Sheets hang off the glass, which gives the top layer content to scroll:
  // a drag on one would elastic-scroll the layer, status bar and all.
  lv_obj_remove_flag(lv_layer_top(), LV_OBJ_FLAG_SCROLLABLE);
  // Mono's dark-mode preference picks the touch scheme too.
  theme::setScheme(uiPrefs().darkMode() ? theme::Scheme::Dark : theme::Scheme::Light);
  wallpaper().begin(ctx.app != nullptr ? ctx.app->sdCard() : nullptr);
  if (panel != nullptr && panel->supportsBrightness()) panel->setBrightness((uint8_t)uiPrefs().backlight());
  if (ctx.sound != nullptr && ctx.sound->hasFineVolume()) ctx.sound->setFineVolume((uint8_t)uiPrefs().volume());
  state::begin();
  _panel = panel;
  _app = ctx.app;
  _messages = ctx.messages;
  _contacts = ctx.contacts;
  _sound = ctx.sound;
  _storage = ctx.storage;
  _autoOffMs = autoOffMs;
  _wakeHomeMs = wakeHomeMs;
  _backPin = backPin;
  buildBar();

  // Back is a one-key keypad. LVGL sends its ESC as LV_EVENT_CANCEL to the
  // focused object: the modal, else a sheet, else the banner, else the screen.
  _keys = lv_group_create();
  if (_backPin >= 0) {
    pinMode(_backPin, INPUT_PULLUP);
    lv_indev_t* back = lv_indev_create();
    lv_indev_set_type(back, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(back, readBack);
    lv_indev_set_user_data(back, this);
    lv_indev_set_group(back, _keys);
  }
  lv_obj_add_event_cb(lv_layer_top(), topResized, LV_EVENT_SIZE_CHANGED, this);
  lv_timer_create(stateTick, 1000, this);
  refreshState();
  _lastInputMs = _wokeAt = millis();
  showSplash(setup);
  return true;
}

void TouchShell::loop(uint32_t nowMs) {
#ifdef MISHMESH_FRAME_PROFILE
  pollDevSerial();
#endif
  // A clock alert rings until dismissed or rung out, screen on or off.
  if (_modalClock != ClockEvent::None && !_ringer.poll(_sound, nowMs)) closeModal();
  if (wallpaper().cardReturned()) {
    if (_on && (atHome() || _lock.shown())) redrawWallpaper();
    else _wallPending = true;
  }
  if (!_on) return;
  // Here, not when Home is built: a wake can rebuild Home while the panel is
  // still dark, and a Home or lock already up would keep the fallback.
  if (_wallPending && (atHome() || _lock.shown())) redrawWallpaper();
  // LVGL counts touches and Back; a user wake reports itself.
  uint32_t idle = lv_display_get_inactive_time(nullptr);
  if (idle < nowMs - _lastInputMs) _lastInputMs = nowMs - idle;
  // A wake for a message or alert restarts the auto-off timer but is not
  // input: the unread reminder keys on real presses.
  uint32_t quiet = nowMs - _lastInputMs;
  if (nowMs - _wokeAt < quiet) quiet = nowMs - _wokeAt;
  // A running stopwatch is being watched, unless the lock is over it.
  bool locked = _lock.shown();
  ScreenId top = _depth > 0 ? _stack[_depth - 1] : ScreenId::Home;
  bool held = !locked && ((top == ScreenId::Clock && _clock.blocksSleep()) ||
                          (top == ScreenId::WallpaperUpload && _wallpaperUpload.serving() &&
                           (quiet < UPLOAD_AWAKE_MS || _wallpaperUpload.receiving())));
  uint32_t autoOff = locked && _autoOffMs > LOCK_IDLE_MS ? LOCK_IDLE_MS : _autoOffMs;
  if (autoOff > 0 && quiet >= autoOff && !held) {
    sleep(nowMs);
    return;
  }
  lvPortLoop();
}

void TouchShell::sleep(uint32_t nowMs) {
  if (!_on) return;
  _wallpaperUpload.pause();
  _drawer.closeNow();
  _appDrawer.closeNow();
  if (uiPrefs().lockScreen() && !_lock.shown()) {
    // A sheet or a confirm belongs to the screen the lock now covers.
    closeSheet();
    if (_confirmFn != nullptr) closeModal();
    _lock.show(this, _sound);
    // The lock has a bar of its own; nothing pulls the drawer over it.
    showBar(false);
    lv_group_add_obj(_keys, _lock.root());
    focusTop();
  }
  lvPortSetActive(false);
  _panel->turnOff();
  _on = false;
  _sleptAt = nowMs;
}

void TouchShell::wake(uint32_t nowMs, bool user) {
  if (_on) return;
  if (user && _wakeHomeMs > 0 && nowMs - _sleptAt >= _wakeHomeMs && _depth > 1 &&
      !inSetup() && !keepOnWake(_stack[_depth - 1]))
    goHome();
  // LVGL timers stood still while asleep: catch up before the first frame.
  refreshState();
  _panel->turnOn();
  lvPortSetActive(true);
  _on = true;
  if (!_lock.shown()) _wallpaperUpload.resume();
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
  state::update(_app, _messages, _contacts, muted);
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
  // In the order they stack: a banner shows over the drawers, so Back closes it
  // first. Only one drawer is out at a time.
  lv_obj_t* top = _modal ? _modal : _sheet ? _sheet : _banner ? _banner : _lock.shown() ? _lock.root()
                 : _drawerScrim ? _drawerScrim : _appDrawerScrim ? _appDrawerScrim : _screen;
  if (top != nullptr) lv_group_focus_obj(top);
}

// Full-bleed: the status bar fades in with Home.
void TouchShell::showSplash(bool setup) {
  lv_obj_t* scr = newScreen();
  lv_obj_set_style_pad_top(scr, 0, 0);
  lv_obj_t* b = box(scr);
  lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(b, theme::space(1), 0);
  lv_obj_center(b);
  label(b, Type::Title, Token::Text, "MeshCore");
  label(b, Type::Small, Token::TextDim, "mishmesh");
  lv_screen_load(scr);
  // The wallpaper is drawn while the splash is on the glass, so Home is built
  // over a finished one and the splash lasts no longer for it.
  uint32_t t0 = millis();
  lv_refr_now(nullptr);
  wallpaper().set(_app != nullptr ? wallpaperFromIndex(_app->wallpaperIndex()) : WallpaperChoice::None);
  uint32_t spent = millis() - t0;
  uint32_t wait = spent < SPLASH_MS ? SPLASH_MS - spent : 0;
  _depth = 1;
  _stack[0] = ScreenId::Home;
  if (setup) {
    _setup.begin(_app);
    _stack[_depth++] = ScreenId::Setup;
  }
  show(_stack[_depth - 1], LV_SCREEN_LOAD_ANIM_FADE_IN, wait);
  lv_obj_fade_in(_bar, SLIDE_MS, wait);
}

// Home picks its ink and cards when it is built: one up already is built
// again when the picture comes or goes (a dev command can do that on Home).
void TouchShell::setWallpaper(WallpaperChoice c) {
  if (_app != nullptr) _app->setWallpaperIndex((uint8_t)c);
  _wallPending = false;
  bool had = wallpaper().has();
  if (c == WallpaperChoice::None) {
    wallpaper().set(c);
  } else {
    lv_obj_t* cover = busyCover("Applying...");
    wallpaper().set(c);
    lv_obj_delete(cover);
  }
  if (wallpaper().has() != had && atHome() && !_appDrawer.lent()) show(ScreenId::Home, LV_SCREEN_LOAD_ANIM_NONE);
  else fitInk();
}

void TouchShell::redrawWallpaper() {
  _wallPending = false;
  if (wallpaper().choice() == WallpaperChoice::None) return;
  lv_obj_t* cover = busyCover("Applying...");
  wallpaper().rebuild();
  lv_obj_delete(cover);
  fitInk();
}

// Each piece of text on the picture re-judged against the new pixels or
// layout: Home (up or kept under an app), the lock and the bar.
void TouchShell::fitInk() {
  fitWallInk(lv_screen_active());
  for (lv_obj_t* k : _kept) fitWallInk(k);
  fitWallInk(lv_layer_top());
  barInk(true);
}

// Queued from the resize event, so the cover renders outside layout.
void TouchShell::wallpaperResized(void* p) {
  TouchShell* self = (TouchShell*)p;
  self->_wallQueued = false;
  self->redrawWallpaper();
}

void TouchShell::buildBar() {
  _bar = box(lv_layer_top());
  lv_obj_set_size(_bar, LV_PCT(100), theme::STATUS_BAR_H);
  lv_obj_set_style_pad_hor(_bar, theme::SIDE_PAD, 0);
  lv_obj_set_flex_flow(_bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_bar, theme::space(2), 0);
  wallZone(_bar);
  _barName = label(_bar, Type::Caption, Token::TextDim, "");
  _barTime = label(_bar, Type::Caption, Token::TextDim, "");
  _barOnImage = false;
  lv_label_bind_text(_barTime, state::clock(), nullptr);
  lv_obj_t* left[] = {_barName, _barTime};
  for (lv_obj_t* l : left) {
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(theme::font(Type::Caption)));
  }
  _barIcons = box(_bar);
  lv_obj_set_size(_barIcons, LV_SIZE_CONTENT, LV_PCT(100));
  lv_obj_set_flex_flow(_barIcons, LV_FLEX_FLOW_ROW_REVERSE);
  lv_obj_set_flex_align(_barIcons, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_barIcons, theme::space(2), 0);
  // Rebuilt only when the set changes, not every second.
  lv_subject_add_observer_obj(state::indicatorsChanged(), indicatorsChanged, _barIcons, this);
  _barBattery = label(_bar, Type::Caption, Token::TextDim, "");
  lv_label_bind_text(_barBattery, state::battery(), nullptr);
  // The app drawer sits lowest on the top layer, under quick settings and
  // the status bar, which are built after it.
  _appDrawer.begin(this);
  _drawer.begin(_bar, _app, _sound, _panel, this);
}

// Quick settings hides the rows above its bottom edge; the app drawer those
// below its top, less the round corners. Lent to Home, the drawer still
// hides the same rows: screens only slide sideways.
void TouchShell::hideUnderSheets() {
  int32_t h = lv_display_get_vertical_resolution(nullptr);
  if (_drawerOffset > 0) wallpaperHidden(0, _drawerOffset - 1);
  else if (_appOffset > 0) wallpaperHidden(h - _appOffset + theme::radius(theme::Radius::Card), h - 1);
  else wallpaperHidden(1, 0);
}

// Off Home's picture, or once quick settings covers the bar or the app
// drawer's scrim has dimmed it past half, the theme's own ink reads better.
void TouchShell::barInk(bool refit) {
  bool onImage = wallpaper().has() && _depth == 1 && _drawerOffset < theme::STATUS_BAR_H &&
                 _appOffset * 2 <= _appHeight;
  if (onImage == _barOnImage && !refit) return;
  _barOnImage = onImage;
  Token dim = onImage ? Token::OnImageDim : Token::TextDim;
  setColor(_barName, dim);
  setColor(_barTime, dim);
  setColor(_barBattery, dim);
  fillIndicators();
}

void TouchShell::showBar(bool shown) {
  if (shown) lv_obj_remove_flag(_bar, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_bar, LV_OBJ_FLAG_HIDDEN);
}

// keepBelow leaves the current screen alive underneath, so coming back finds
// it as it was (scroll position, read state) instead of rebuilt.
void TouchShell::push(ScreenId id, bool keepBelow) {
  if (_replace && _depth > 1) leaving(_stack[--_depth]);
  _replace = false;
  if (_depth >= MAX_DEPTH) return;
  if (keepBelow) _kept[_depth - 1] = _screen;
  // Nothing opens under the app drawer unless it is riding a launch.
  if (!_appDrawer.lent()) _appDrawer.closeNow();
  // An app slides in over Home; deeper screens push the one before aside.
  lv_screen_load_anim_t anim = _depth == 1 ? LV_SCREEN_LOAD_ANIM_OVER_LEFT : LV_SCREEN_LOAD_ANIM_MOVE_LEFT;
  _stack[_depth++] = id;
  show(id, anim, 0, !keepBelow);
}

void TouchShell::pop() {
  if (_depth <= 1) return;
  if (_stack[_depth - 1] == ScreenId::Setup) {
    _setup.previous();
    return;
  }
  leaving(_stack[_depth - 1]);
  _depth--;
  lv_obj_t* kept = _kept[_depth - 1];
  _kept[_depth - 1] = nullptr;
  lv_screen_load_anim_t anim = _depth == 1 ? LV_SCREEN_LOAD_ANIM_OUT_RIGHT : LV_SCREEN_LOAD_ANIM_MOVE_RIGHT;
  if (kept != nullptr) {
    closeSheet();
    if (_confirmFn != nullptr) closeModal();
    load(kept, anim, 0, false);
  }
  else show(_stack[_depth - 1], anim);
}

void TouchShell::goHome() {
  _backToDrawer = false;
  for (int i = _depth - 1; i > 0; i--) leaving(_stack[i]);
  for (int i = 0; i < MAX_DEPTH; i++) {
    if (_kept[i] != nullptr) lv_obj_delete(_kept[i]);
    _kept[i] = nullptr;
  }
  _depth = 1;
  show(ScreenId::Home, LV_SCREEN_LOAD_ANIM_NONE);
}

// Called for every stack entry that is removed. The radio draft is applied
// here so one reconfigure covers all the edits made on the screen.
void TouchShell::leaving(ScreenId id) {
  if (id == ScreenId::Radio) _radio.commit();
}

// Screens inside a chat, and anything with typing in it, survive the screen
// going off; the rest return home after the wake-home delay.
bool TouchShell::keepOnWake(ScreenId id) const {
  if (id == ScreenId::Clock) return _clock.keepOnWake();
  return id == ScreenId::Thread || id == ScreenId::Compose || id == ScreenId::Path ||
         id == ScreenId::ChatSettings || id == ScreenId::Share || id == ScreenId::TextEntry ||
         id == ScreenId::Login || id == ScreenId::RemoteConsole;
}

// Screens in between are dropped without being shown; only the last step
// animates.
void TouchShell::back(int levels) {
  while (levels-- > 1 && _depth > 2) {
    leaving(_stack[_depth - 1]);
    _depth--;
    if (_kept[_depth - 1] != nullptr) {
      lv_obj_delete(_kept[_depth - 1]);
      _kept[_depth - 1] = nullptr;
    }
  }
  pop();
}

void TouchShell::openChatSettings(const ConvoKey& k) {
  _targetKey = k;
  push(ScreenId::ChatSettings, true);
}

void TouchShell::openMessagesSettings() { push(ScreenId::MessagesSettings); }

void TouchShell::openShare(const ConvoKey& k) {
  _targetKey = k;
  push(ScreenId::Share);
}

void TouchShell::openQuickReplies() { push(ScreenId::QuickReplies); }

// The screen below is rebuilt on return, so it shows whatever done stored.
void TouchShell::openTextEntry(const char* title, const char* initial, int maxBytes, TextFn done, void* ctx) {
  snprintf(_text.title, sizeof(_text.title), "%s", title);
  snprintf(_text.initial, sizeof(_text.initial), "%s", initial ? initial : "");
  _text.maxBytes = maxBytes < TEXT_ENTRY_MAX ? maxBytes : TEXT_ENTRY_MAX;
  _text.done = done;
  _text.ctx = ctx;
  push(ScreenId::TextEntry);
}

// The screen below is rebuilt on return, so it shows what done stored.
void TouchShell::openWheel(const char* title, const WheelColumn* cols, int n, WheelFn done, void* ctx) {
  snprintf(_wheelSpec.title, sizeof(_wheelSpec.title), "%s", title);
  _wheelSpec.n = n < WheelScreen::MAX_COLUMNS ? n : WheelScreen::MAX_COLUMNS;
  for (int i = 0; i < _wheelSpec.n; i++) _wheelSpec.cols[i] = cols[i];
  _wheelSpec.done = done;
  _wheelSpec.ctx = ctx;
  push(ScreenId::Wheel);
}

void TouchShell::openCityPicker(const char* title, CityMarkFn marked, CityFn pick, void* ctx) {
  snprintf(_citySpec.title, sizeof(_citySpec.title), "%s", title);
  _citySpec.marked = marked;
  _citySpec.pick = pick;
  _citySpec.ctx = ctx;
  push(ScreenId::CityPicker);
}

void TouchShell::openSettingsSection(SettingsSection s) {
  switch (s) {
    case SettingsSection::Contacts: openContactsSettings(); break;
    case SettingsSection::Messages: openMessagesSettings(); break;
    case SettingsSection::Wifi: openWifi(); break;
    case SettingsSection::Time: openClockSettings(); break;
    case SettingsSection::Display: push(ScreenId::DisplaySettings); break;
    case SettingsSection::Home: push(ScreenId::HomeSettings); break;
    case SettingsSection::Battery: push(ScreenId::BatterySettings); break;
    case SettingsSection::Advert: push(ScreenId::AdvertSettings); break;
    case SettingsSection::Radio:
      _radio.begin(_app);
      push(ScreenId::Radio);
      break;
    case SettingsSection::Experimental: push(ScreenId::Experimental); break;
    case SettingsSection::SystemInfo: push(ScreenId::SystemInfo); break;
    default: break;
  }
}

void TouchShell::openChat(const ConvoKey& k, const char* name) {
  _threadKey = k;
  snprintf(_threadName, sizeof(_threadName), "%s", name ? name : "");
  push(ScreenId::Thread);
}

void TouchShell::openContact(const uint8_t* pubKey) {
  memcpy(_contactKey, pubKey, PUBKEY_LEN);
  push(ScreenId::ContactDetail);
}

// The key is already the detail's, which stays below and is rebuilt on return.
void TouchShell::openTelemetry(const uint8_t* pubKey) {
  memcpy(_contactKey, pubKey, PUBKEY_LEN);
  push(ScreenId::Telemetry);
}

void TouchShell::openServer(const uint8_t* pubKey) {
  ContactView v;
  if (!findContact(_contacts, pubKey, 6, v)) return;
  if (!_contacts->isLoggedIn(pubKey)) {
    memcpy(_contactKey, v.pubKey, PUBKEY_LEN);
    push(ScreenId::Login);
  } else if (v.type == (uint8_t)ContactKind::Room) {
    openChat(directKey(pubKey), v.name);
  } else {
    openRepeater(pubKey);
  }
}

void TouchShell::openRepeater(const uint8_t* pubKey) {
  memmove(_contactKey, pubKey, PUBKEY_LEN);
  push(ScreenId::Repeater);
}

void TouchShell::openRemote(RemotePage page, int section) {
  static const ScreenId IDS[] = {ScreenId::RemoteStatus,  ScreenId::RemoteConsole, ScreenId::RemoteFields,
                                 ScreenId::RemoteRadio,   ScreenId::RemoteAcl,     ScreenId::RemoteRegions,
                                 ScreenId::RemoteIdentity, ScreenId::RemoteNeighbors};
  RemoteScreen* screens[] = {&_remoteStatus, &_remoteConsole, &_remoteFields,   &_remoteRadio,
                             &_remoteAcl,    &_remoteRegions, &_remoteIdentity, &_remoteNeighbors};
  if (page == RemotePage::Fields) _remoteFields.setSection(section);
  screens[(int)page]->begin(_contacts, _contactKey);
  push(IDS[(int)page]);
}

void TouchShell::openContactPicker(const char* title, ContactKind kind, ContactFn pick, void* ctx) {
  snprintf(_pickSpec.title, sizeof(_pickSpec.title), "%s", title);
  _pickSpec.kind = kind;
  _pickSpec.pick = pick;
  _pickSpec.ctx = ctx;
  push(ScreenId::ContactPicker);
}

void TouchShell::openJoinChannel() {
  _joinChannel.begin();
  push(ScreenId::JoinChannel);
}

void TouchShell::setupDone() {
  _depth = 1;
  show(ScreenId::Home, LV_SCREEN_LOAD_ANIM_FADE_IN);
}

// Compose and Path sit on top of the thread without closing it.
void TouchShell::openCompose(const ConvoKey& k, const char* seed) {
  _targetKey = k;
  snprintf(_composeSeed, sizeof(_composeSeed), "%s", seed ? seed : "");
  push(ScreenId::Compose, true);
}

void TouchShell::openPath(const ConvoKey& k, int msgIndex) {
  _targetKey = k;
  _pathIndex = msgIndex;
  push(ScreenId::Path, true);
}

void TouchShell::alert(const char* title, const char* body) { showModal(title, body, ClockEvent::None); }

#ifdef MISHMESH_TOUCH_ROTATION
void TouchShell::setRotation(int quarters) {
  uiPrefs().setRotation(quarters);
  if (_rotQueued) return;
  _rotQueued = true;
  if (lv_async_call(applyRotation, this) != LV_RESULT_OK) {
    _rotQueued = false;
    rotationFailed();
  }
}

// Runs from lv_timer_handler, outside any event and any render.
void TouchShell::applyRotation(void* p) {
  TouchShell* self = (TouchShell*)p;
  self->_rotQueued = false;
  int q = uiPrefs().rotation();
  if (q == self->_rotApplied) return;
  if (turnPanel(q)) self->_rotApplied = q;
  else self->rotationFailed();
}

void TouchShell::rotationFailed() {
  uiPrefs().setRotation(_rotApplied);
  if (_stack[_depth - 1] == ScreenId::DisplaySettings) _displaySettings.showOrientation();
  alert("Orientation", "Could not rotate the screen.");
}
#endif

void TouchShell::show(ScreenId id, lv_screen_load_anim_t anim, uint32_t delay, bool deleteOld) {
  // A sheet or a confirm belongs to the screen it was opened on. Alerts and
  // clock alarms stay up across screens.
  closeSheet();
  if (_confirmFn != nullptr) closeModal();
  lv_obj_t* scr = nullptr;
  switch (id) {
    case ScreenId::Home: scr = buildHome(); break;
    case ScreenId::Messages: scr = _messagesScreen.build(_messages, _app, this); break;
    case ScreenId::Thread:
      _chatSvc = _threadSvc ? _threadSvc : _messages;
      _threadSvc = nullptr;
      scr = _thread.build(_chatSvc, _app, this, _threadKey, _threadName[0] ? _threadName : nullptr);
      break;
    case ScreenId::Compose: scr = _compose.build(_chatSvc, _app, _storage, this, _targetKey, _composeSeed); break;
    case ScreenId::Path: scr = _path.build(_chatSvc, this, _targetKey, _pathIndex); break;
    case ScreenId::ChatSettings: scr = _chatSettings.build(_chatSvc, _app, _sound, this, _targetKey); break;
    case ScreenId::MessagesSettings: scr = _messagesSettings.build(_messages, _app, _sound, this); break;
    case ScreenId::Share: scr = _share.build(_chatSvc, this, _targetKey); break;
    case ScreenId::QuickReplies: scr = _quickReplies.build(this); break;
    case ScreenId::Contacts: scr = _contactsScreen.build(_contacts, _app, this); break;
    case ScreenId::ContactDetail: scr = _contactDetail.build(_contacts, _app, this, _contactKey); break;
    case ScreenId::Telemetry: {
      ContactView v;
      bool known = findContact(_contacts, _contactKey, 6, v);
      scr = _telemetry.build(_contacts, this, _contactKey, known ? v.name : "Telemetry");
      break;
    }
    case ScreenId::ContactPicker:
      scr = _contactPicker.build(_contacts, _app, this, _pickSpec.title, _pickSpec.kind, _pickSpec.pick, _pickSpec.ctx);
      break;
    case ScreenId::JoinChannel: scr = _joinChannel.build(_messages, this); break;
    case ScreenId::Login: {
      ContactView v = {};
      v.name = "";
      findContact(_contacts, _contactKey, 6, v);
      v.pubKey = _contactKey;
      scr = _login.build(_contacts, _storage, this, v);
      break;
    }
    case ScreenId::Repeater: scr = _repeater.build(_contacts, _app, this, _contactKey); break;
    case ScreenId::RemoteStatus: scr = _remoteStatus.build(this); break;
    case ScreenId::RemoteConsole: scr = _remoteConsole.build(this); break;
    case ScreenId::RemoteFields: scr = _remoteFields.build(this); break;
    case ScreenId::RemoteRadio: scr = _remoteRadio.build(this); break;
    case ScreenId::RemoteAcl: scr = _remoteAcl.build(this); break;
    case ScreenId::RemoteRegions: scr = _remoteRegions.build(this); break;
    case ScreenId::RemoteIdentity: scr = _remoteIdentity.build(this); break;
    case ScreenId::RemoteNeighbors: scr = _remoteNeighbors.build(this); break;
    case ScreenId::Advert: scr = _advert.build(_contacts, _app, this); break;
    case ScreenId::Airtime: scr = _airtime.build(_app, this); break;
    case ScreenId::About: scr = _about.build(_app, this); break;
    case ScreenId::Setup: scr = _setup.build(this); break;
    case ScreenId::Discover: scr = _discover.build(_contacts, _app, this); break;
    case ScreenId::Wifi: scr = _wifi.build(_app, this); break;
    case ScreenId::ContactsSettings: scr = _contactsSettings.build(_contacts, this); break;
    case ScreenId::Settings: scr = _settings.build(_app, this); break;
    case ScreenId::DisplaySettings: scr = _displaySettings.build(_app, _panel, this); break;
    case ScreenId::HomeSettings: scr = _homeSettings.build(this); break;
    case ScreenId::BatterySettings: scr = _batterySettings.build(_app, this); break;
    case ScreenId::AdvertSettings: scr = _advertSettings.build(_app, this); break;
    case ScreenId::Radio: scr = _radio.build(_app, this); break;
    case ScreenId::Experimental: scr = _experimental.build(_app, this); break;
    case ScreenId::SystemInfo: scr = _systemInfo.build(_app, this); break;
    case ScreenId::Wallpaper: scr = _wallpaperScreen.build(this); break;
    case ScreenId::WallpaperUpload: scr = _wallpaperUpload.build(_app, this); break;
    case ScreenId::Game2048: scr = _game2048.build(_storage, this); break;
    case ScreenId::Clock: scr = _clock.build(_app, _sound, this); break;
    case ScreenId::ClockSettings: scr = _clockSettings.build(_app, _sound, this); break;
    case ScreenId::PomodoroSetup: scr = _pomodoroSetup.build(this); break;
    case ScreenId::Wheel:
      scr = _wheel.build(this, _wheelSpec.title, _wheelSpec.cols, _wheelSpec.n, _wheelSpec.done, _wheelSpec.ctx);
      break;
    case ScreenId::CityPicker:
      scr = _cityPicker.build(this, _citySpec.title, _citySpec.marked, _citySpec.pick, _citySpec.ctx);
      break;
    case ScreenId::TextEntry:
      scr = _textEntry.build(_storage, this, _text.title, _text.initial, _text.maxBytes, _text.done, _text.ctx);
      break;
  }
  // Like the mono app menu: an app opened from the drawer goes back to it,
  // already open on Home as the app slides off.
  if (id == ScreenId::Home && _backToDrawer) {
    _backToDrawer = false;
    _appDrawer.openNow();
    _appDrawer.lendTo(scr, false);
  }
  load(scr, anim, delay, true, deleteOld);
}

void TouchShell::load(lv_obj_t* scr, lv_screen_load_anim_t anim, uint32_t delay, bool fresh,
                      bool deleteOld) {
  // The outgoing screen takes no more Back while it slides out.
  if (_screen != nullptr) lv_group_remove_obj(_screen);
  _screen = scr;
  lv_group_add_obj(_keys, scr);
  // A tap must not steal Back's focus from a banner or modal.
  if (fresh) {
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_event_cb(scr, screenBack, LV_EVENT_CANCEL, this);
    lv_obj_add_event_cb(scr, screenDeleted, LV_EVENT_DELETE, this);
  }
  focusTop();
  // The name is read again on each return home: it may have been renamed.
  bool home = _depth == 1;
  if (home) setText(_barName, _app ? _app->nodeName() : "");
  if (home) lv_obj_remove_flag(_barName, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_barName, LV_OBJ_FLAG_HIDDEN);
  if (home) lv_obj_add_flag(_barTime, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(_barTime, LV_OBJ_FLAG_HIDDEN);
  barInk();
  uint32_t time = anim == LV_SCREEN_LOAD_ANIM_NONE ? 0 : SLIDE_MS;
  lv_screen_load_anim(scr, anim, time, delay, deleteOld);
}

void TouchShell::screenBack(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->pop(); }

void TouchShell::screenDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  // A newer screen is usually up already while this one slides out.
  if (self->_screen == lv_event_get_target(e)) self->_screen = nullptr;
}

void TouchShell::indicatorsChanged(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  ((TouchShell*)lv_observer_get_user_data(o))->fillIndicators();
}

void TouchShell::fillIndicators() {
  static const theme::Icon ICON[] = {theme::Icon::VolumeOff, theme::Icon::Satellite, theme::Icon::Bluetooth,
                                     theme::Icon::Repeater, theme::Icon::Alarm, theme::Icon::Timer,
                                     theme::Icon::Pomodoro, theme::Icon::Stopwatch, theme::Icon::Wifi};
  IndicatorState ind[MAX_INDICATORS];
  int n = state::indicators(ind, MAX_INDICATORS);
  lv_obj_clean(_barIcons);
  for (int i = 0; i < n; i++) {
    theme::Icon icon = ICON[(int)ind[i].what];
    if (ind[i].what == Indicator::Bluetooth && ind[i].emphasised) icon = theme::Icon::BluetoothConnected;
    Token ink = ind[i].emphasised ? Token::Accent : _barOnImage ? Token::OnImageDim : Token::TextDim;
    iconLabel(_barIcons, icon, 14, ink);
  }
  if (_barOnImage) fitWallInk(_bar);
}

lv_obj_t* TouchShell::buildHome() {
  lv_obj_t* scr = newScreen();
  wallpaperBackdrop(scr, scr, false);
  bool glass = wallpaper().has();
  lv_obj_set_style_pad_hor(scr, theme::SIDE_PAD, 0);
  // Below the status bar by what Home's own bar row and gap used to take.
  lv_obj_set_style_pad_top(scr, theme::STATUS_BAR_H + theme::space(3) + theme::space(2), 0);
  lv_obj_set_style_pad_bottom(scr, theme::space(4), 0);
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(scr, theme::space(2), 0);

  lv_obj_t* clock = label(scr, Type::Display, wallInk(Token::Text), "");
  // Digits have no descenders: drop the space the font keeps below them.
  lv_obj_set_height(clock, lv_font_get_line_height(theme::font(Type::Display)) - theme::font(Type::Display)->base_line);
  lv_obj_set_style_margin_top(clock, theme::space(3), 0);
  lv_label_bind_text(clock, state::clock(), nullptr);
  lv_label_bind_text(label(scr, Type::Small, wallInk(Token::TextDim), ""), state::date(), nullptr);

  lv_obj_t* unread = tappableCard(scr, openMessages, this);
  if (glass) setGlass(unread);
  lv_obj_set_size(unread, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_margin_top(unread, theme::space(5), 0);
  lv_obj_set_style_pad_hor(unread, theme::space(4), 0);
  lv_obj_set_style_pad_ver(unread, theme::space(4), 0);
  lv_obj_set_style_pad_row(unread, theme::space(0), 0);
  lv_obj_set_flex_flow(unread, LV_FLEX_FLOW_COLUMN);
  lv_label_bind_text(label(unread, Type::BodyStrong, wallInk(Token::Text), ""), state::unreadTitle(), nullptr);
  lv_obj_t* preview = label(unread, Type::Small, wallInk(Token::TextDim), "");
  oneLine(preview);
  lv_label_bind_text(preview, state::unreadPreview(), nullptr);
  _drawer.pullFrom(unread);
  _appDrawer.pullFrom(unread);
  lv_obj_add_event_cb(unread, slidOff, LV_EVENT_PRESSING, nullptr);
  lv_subject_add_observer_obj(state::unreadCount(), unreadShown, unread, nullptr);

  lv_obj_t* spacer = box(scr);
  lv_obj_set_flex_grow(spacer, 1);
  lv_obj_set_width(spacer, LV_PCT(100));

  lv_obj_t* row = box(scr);
  lv_obj_set_size(row, LV_PCT(100), DOCK_ICON);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  // An empty slot leaves no gap; the others share the row.
  for (int i = 0; i < UiPrefs::TOUCH_SHORTCUTS; i++) {
    int app = uiPrefs().touchShortcut(i);
    if (app == UiPrefs::SHORTCUT_NONE) continue;
    lv_obj_t* b = appTile(row, app, Style::DockIcon, DOCK_ICON, DOCK_GLYPH);
    lv_obj_set_user_data(b, (void*)(uintptr_t)app);
    pressTarget(b, shortcutClicked);
  }
  lv_obj_t* grid = iconTile(row, DOCK_ICON, theme::Icon::Grid, DOCK_GLYPH);
  lv_obj_add_style(grid, theme::style(Style::Card), 0);
  if (glass) {
    setGlass(grid);
    setColor(lv_obj_get_child(grid, 0), wallInk(Token::Text));
  }
  lv_obj_add_style(grid, theme::style(Style::DockIcon), 0);
  pressTarget(grid, openApps);
  _drawer.pullFrom(scr);
  _appDrawer.pullFrom(scr);
  fitWallInk(scr);
  return scr;
}

void TouchShell::drawerOpened(lv_obj_t* scrim) {
  _drawerScrim = scrim;
  lv_group_add_obj(_keys, scrim);
  focusTop();
}

void TouchShell::drawerClosed() {
  if (_drawerScrim != nullptr) lv_group_remove_obj(_drawerScrim);
  _drawerScrim = nullptr;
  focusTop();
}

void TouchShell::drawerMoved(int32_t offset) {
  _drawerOffset = offset;
  hideUnderSheets();
  barInk();
}

void TouchShell::appDrawerOpened(lv_obj_t* scrim) {
  _appDrawerScrim = scrim;
  lv_group_add_obj(_keys, scrim);
  focusTop();
}

void TouchShell::appDrawerClosed() {
  if (_appDrawerScrim != nullptr) lv_group_remove_obj(_appDrawerScrim);
  _appDrawerScrim = nullptr;
  focusTop();
}

void TouchShell::themeChanged() {
  theme::setScheme(uiPrefs().darkMode() ? theme::Scheme::Dark : theme::Scheme::Light);
  redrawWallpaper();
}

// The card is only there while something is unread; it fades in and out.
void TouchShell::unreadShown(lv_observer_t* o, lv_subject_t* s) {
  lv_obj_t* card = lv_observer_get_target_obj(o);
  fadeShow(card, lv_subject_get_int(s) > 0);
}

// A tap on a dock icon still launches; a swipe that starts on one pulls
// whichever sheet it heads for.
void TouchShell::pressTarget(lv_obj_t* obj, lv_event_cb_t onClick) {
  _drawer.pullFrom(obj);
  _appDrawer.pullFrom(obj);
  lv_obj_add_event_cb(obj, onClick, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(obj, slidOff, LV_EVENT_PRESSING, nullptr);
  lv_obj_add_style(obj, theme::style(Style::AppIconPressed), LV_STATE_PRESSED);
}

bool TouchShell::pulled() const { return _drawer.dragged() || _appDrawer.dragged(); }

void TouchShell::openMessages(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->pulled() || !releasedOn(e)) return;
  self->push(ScreenId::Messages);
}

void TouchShell::openApps(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->pulled() || !releasedOn(e)) return;
  self->_appDrawer.open();
}

// The drawer stays up on Home while the app slides in over both, then goes
// back shut; Back is the app's from the start.
void TouchShell::launchApp(apps::App app) {
  if (_depth == 1 && _screen != nullptr) {
    _backToDrawer = true;
    _appDrawer.lendTo(_screen, true);
    appDrawerClosed();
  }
  openApp(app);
  // Nothing was pushed (an app without a touch screen): no transition will
  // hand the drawer back.
  if (_depth == 1 && _appDrawer.lent()) {
    _backToDrawer = false;
    _appDrawer.takeBack();
  }
}

void TouchShell::appDrawerMoved(int32_t offset, int32_t height) {
  _drawer.coverHint(offset, height);
  _appOffset = offset;
  _appHeight = height;
  hideUnderSheets();
  barInk();
}

void TouchShell::openApp(apps::App app) {
  if (app == apps::App::Messages) push(ScreenId::Messages);
  else if (app == apps::App::Contacts) push(ScreenId::Contacts);
  else if (app == apps::App::Settings) push(ScreenId::Settings);
  else if (app == apps::App::Game2048) push(ScreenId::Game2048);
  else if (app == apps::App::Advert) push(ScreenId::Advert);
  else if (app == apps::App::Airtime) push(ScreenId::Airtime);
  else if (app == apps::App::About) push(ScreenId::About);
  else if (app == apps::App::Clock) {
    _clock.resetTab();
    push(ScreenId::Clock);
  }
}

void TouchShell::shortcutClicked(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->pulled() || !releasedOn(e)) return;
  int app = (int)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  self->openApp((apps::App)app);
}

void TouchShell::backClicked(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->pop(); }

static int32_t bannerWidth() { return lv_display_get_horizontal_resolution(nullptr) - 2 * theme::space(3); }

void TouchShell::showMessageAlert(const ConvoKey& c, MsgAlert how) {
  if (how == MsgAlert::WakeAndBanner) wake(millis(), false);
  refreshState();
  if (how == MsgAlert::Bubble || _messages == nullptr) return;

  ChatRow row;
  bool found = findChat(*_messages, c, row);
  char preview[PREVIEW_LEN];
  formatMentions(found ? row.preview : "", preview, sizeof(preview));

  closeBanner();
  _bannerKey = c;
  _banner = card(lv_layer_top());
  lv_obj_set_size(_banner, bannerWidth(), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(_banner, theme::space(4), 0);
  lv_obj_set_flex_flow(_banner, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(_banner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(_banner, bannerClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_banner, bannerBack, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_banner, bannerDeleted, LV_EVENT_DELETE, this);
  label(_banner, Type::BodyStrong, Token::Text, found ? row.name : "New message");
  oneLine(label(_banner, Type::Small, Token::TextDim, preview));
  lv_obj_align(_banner, LV_ALIGN_TOP_MID, 0, theme::space(3));
  lv_obj_remove_flag(_banner, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  if (_modal != nullptr) lv_obj_move_foreground(_modal);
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
  // Without this the slide-out replaces the slide-in the moment it is
  // started: same object, same setter.
  lv_anim_set_early_apply(&a, false);
  lv_anim_set_values(&a, theme::space(3), hidden);
  lv_anim_set_delay(&a, BANNER_SLIDE_MS + BANNER_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
}

// A banner up across a rotation keeps its margins.
void TouchShell::topResized(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->_banner != nullptr) lv_obj_set_width(self->_banner, bannerWidth());
  // A rotation: the wallpaper is drawn again for the new shape.
  if (wallpaper().choice() != WallpaperChoice::None && !self->_wallQueued &&
      lv_async_call(wallpaperResized, self) == LV_RESULT_OK)
    self->_wallQueued = true;
}

void TouchShell::closeBanner() {
  if (_banner != nullptr) lv_obj_delete(_banner);
}

// Opens the chat it is about, unless the lock or the first-boot setup is up.
void TouchShell::bannerClicked(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  self->closeBanner();
  if (self->_lock.shown() || self->inSetup()) return;
  self->_drawer.closeNow();
  self->jumpToChat(self->_bannerKey);
}

// There is one thread screen, so whatever is open makes way, down to the
// Messages list if that is where it started.
void TouchShell::jumpToChat(const ConvoKey& k) {
  int base = _depth > 1 && _stack[1] == ScreenId::Messages ? 2 : 1;
  for (int i = _depth - 1; i >= base; i--) {
    leaving(_stack[i]);
    if (_kept[i - 1] != nullptr) lv_obj_delete(_kept[i - 1]);
    _kept[i - 1] = nullptr;
  }
  _depth = base;
  _backToDrawer = false;
  openChat(k, "");
}

void TouchShell::bannerBack(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->closeBanner(); }

static int32_t toastTop() { return lv_display_get_vertical_resolution(nullptr) - theme::ROW_H - theme::space(5); }

static void setOpacity(void* obj, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)obj, (lv_opa_t)v, 0); }

void TouchShell::toast(const char* text) {
  static const uint32_t SHOWN_MS = 2200, FADE_MS = 160;
  if (_toast != nullptr) lv_obj_delete(_toast);
  _toast = card(lv_layer_top());
  lv_obj_set_size(_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_max_width(_toast, bannerWidth(), 0);
  lv_obj_set_style_pad_hor(_toast, theme::space(5), 0);
  lv_obj_set_style_pad_ver(_toast, theme::space(3), 0);
  // It answers a tap; it never takes one.
  lv_obj_remove_flag(_toast, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* l = label(_toast, Type::Small, Token::Text, text);
  lv_obj_set_style_max_width(l, bannerWidth() - 2 * theme::space(5), 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_align(_toast, LV_ALIGN_TOP_MID, 0, toastTop());
  lv_obj_add_event_cb(_toast, toastDeleted, LV_EVENT_DELETE, this);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _toast);
  lv_anim_set_exec_cb(&a, setOpacity);
  lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_duration(&a, FADE_MS);
  lv_anim_start(&a);
  // As with the banner: applied early, this one would replace the fade-in.
  lv_anim_set_early_apply(&a, false);
  lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
  lv_anim_set_delay(&a, SHOWN_MS);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
}

void TouchShell::toastDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->_toast == lv_event_get_target(e)) self->_toast = nullptr;
}

void TouchShell::bannerDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->_banner != lv_event_get_target(e)) return;
  self->_banner = nullptr;
  self->focusTop();
}

void TouchShell::showClockAlert(ClockEvent ev) {
  wake(millis(), false);
  char detail[16];
  formatClockAlertDetail(detail, sizeof(detail), ev, _app != nullptr && _app->timeFormat12h());
  showModal(clockAlertTitle(ev), detail, ev);
  _ringer.start(ev);
}

void TouchShell::showContactsFull(uint16_t used, uint16_t max) {
  char body[48];
  snprintf(body, sizeof(body), "%u of %u used. New contacts are not added.", (unsigned)used, (unsigned)max);
  wake(millis(), false);
  showModal("Contacts full", body, ClockEvent::None);
}

// With an action the modal is a Cancel / action choice for confirm().
void TouchShell::showModal(const char* title, const char* body, ClockEvent clock, const char* action) {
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
  if (action == nullptr) {
    lv_obj_set_size(accentButton(c, "Dismiss", modalDismiss, this), LV_PCT(100), MODAL_BTN_H);
  } else {
    lv_obj_t* row = box(c);
    lv_obj_set_size(row, LV_PCT(100), MODAL_BTN_H);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, theme::space(3), 0);
    lv_obj_t* cancel = button(row, modalDismiss, this);
    lv_obj_set_height(cancel, LV_PCT(100));
    lv_obj_set_flex_grow(cancel, 1);
    lv_obj_center(label(cancel, Type::BodyStrong, Token::Text, "Cancel"));
    // Every confirm guards something that cannot be undone.
    lv_obj_t* ok = button(row, confirmClicked, this);
    lv_obj_add_style(ok, theme::style(theme::Style::DangerButton), 0);
    lv_obj_center(label(ok, Type::BodyStrong, Token::OnDanger, action));
    lv_obj_set_height(ok, LV_PCT(100));
    lv_obj_set_flex_grow(ok, 1);
  }
  lv_obj_add_event_cb(_modal, modalDismiss, LV_EVENT_CANCEL, this);
  lv_group_add_obj(_keys, _modal);
  focusTop();
  lv_obj_fade_in(_modal, MODAL_FADE_MS, 0);
}

// The modal stops being the modal at once and fades out on its own. Its scrim
// keeps swallowing touches until it is gone.
void TouchShell::closeModal() {
  if (_modal == nullptr) return;
  if (_modalClock != ClockEvent::None) {
    clockService().acknowledge();
    _ringer.stop(_sound);
  }
  _modalClock = ClockEvent::None;
  _confirmFn = nullptr;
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

void TouchShell::confirm(const char* title, const char* body, const char* action, ConfirmFn fn,
                         void* ctx) {
  showModal(title, body, ClockEvent::None, action);
  _confirmFn = fn;
  _confirmCtx = ctx;
}

void TouchShell::confirmClicked(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  ConfirmFn fn = self->_confirmFn;
  void* ctx = self->_confirmCtx;
  self->closeModal();
  if (fn != nullptr) fn(ctx);
}

void TouchShell::openSheet(const char* const* rows, int n, PickFn pick, void* ctx, int checked) {
  closeSheet();
  _sheetPick = pick;
  _sheetCtx = ctx;
  _sheet = scrim();
  lv_obj_add_event_cb(_sheet, sheetDismiss, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_sheet, sheetDismiss, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_sheet, sheetDeleted, LV_EVENT_DELETE, this);

  lv_obj_t* c = card(_sheet);
  lv_obj_set_size(c, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_max_height(c, LV_PCT(75), 0);
  lv_obj_set_style_pad_all(c, theme::space(2), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  // Long lists (ten quick replies) scroll inside the sheet.
  lv_obj_add_flag(c, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(c, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_t* current = nullptr;
  for (int i = 0; i < n; i++) {
    lv_obj_t* r = listRow(c);
    lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
    lv_obj_set_style_pad_hor(r, theme::space(4), 0);
    lv_obj_set_user_data(r, (void*)(intptr_t)i);
    lv_obj_add_event_cb(r, sheetRowClicked, LV_EVENT_CLICKED, this);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* l = label(r, Type::Body, Token::Text, rows[i]);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    if (i == checked) {
      iconLabel(r, theme::Icon::Check, 18, Token::Accent);
      current = r;
    }
  }
  lv_group_add_obj(_keys, _sheet);
  focusTop();

  lv_obj_update_layout(c);
  // A long list (eighteen keyboard languages) opens on the current choice.
  if (current != nullptr) lv_obj_scroll_to_view(current, LV_ANIM_OFF);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, c);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_values(&a, lv_obj_get_height(c), 0);
  lv_anim_set_duration(&a, BANNER_SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

static void sheetSlide(void* scrim, int32_t y) { lv_obj_set_y(lv_obj_get_child((lv_obj_t*)scrim, 0), y); }

// The sheet is gone at once for Back and focus, and slides away on its own.
void TouchShell::closeSheet() {
  if (_sheet == nullptr) return;
  lv_obj_t* s = _sheet;
  _sheet = nullptr;
  lv_group_remove_obj(s);
  lv_obj_t* card = lv_obj_get_child(s, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, s);
  lv_anim_set_exec_cb(&a, sheetSlide);
  lv_anim_set_values(&a, lv_obj_get_y(card), lv_obj_get_height(card));
  lv_anim_set_duration(&a, BANNER_SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
  lv_obj_fade_out(s, BANNER_SLIDE_MS, 0);
  focusTop();
}

void TouchShell::sheetRowClicked(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  int row = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  PickFn pick = self->_sheetPick;
  void* ctx = self->_sheetCtx;
  self->closeSheet();
  if (pick != nullptr) pick(ctx, row);
}

// Taps on the card or its rows land on them, so a click on the scrim itself
// is a tap outside the sheet.
void TouchShell::sheetDismiss(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_CANCEL || lv_event_get_target(e) == self->_sheet) self->closeSheet();
}

void TouchShell::sheetDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  if (self->_sheet != lv_event_get_target(e)) return;
  self->_sheet = nullptr;
  self->focusTop();
}

#ifdef MISHMESH_FRAME_PROFILE
// Dev builds only, and never with the USB companion env: these share Serial
// with the app link.
//   SOAK    open/close Messages, threads, compose, settings, banners, alerts and sheets;
//           report the LVGL pool
//   FLING   scroll the open Messages list to the end and back
//   SHOT    dump the last frame; LAYOUT  coordinates of the screen's children
//   BANNER, MODAL, SHEET, CONFIRM  show one, to look at; TAP / HOLD x y  a short / long touch
//   THREAD100  a synthetic full thread; KBD xx  keyboard layout code
//   WAKE  wake the panel; SCROLLEND  scroll the screen's list to its end
//   DRAG y1 y2  a vertical swipe at x 160
//   WALL n  set and save wallpaper n; WALLT  redraw it now, print timing and heap
//   WALLSHOW 0|1|off  the sharp / blurred buffer over everything, for a SHOT
//   WALLSAVE  write the sharp buffer (shade and all) as this orientation's custom file; SD  card state
//   WALLPICK  open the wallpaper picker; LOCK  sleep and wake onto the lock screen
//   WALLUP  open the upload screen; HEAP  free internal and PSRAM heap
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
  // Chat 0 holds a full 100-message thread of mixed lengths and senders.
  int messageCount(const ConvoKey& k) const override { return k.type == 1 && k.id[0] == 0 ? PER_CHAT_CAP : 0; }
  bool getMessage(const ConvoKey& k, int i, MessageView& m) const override {
    static const char* const TEXTS[] = {
      "ok",
      "Pong! SPC2 | Path: 7566",
      "Heading out to the ridge repeater now, will check the antenna and report back in an hour or so.",
      "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82, \xD0\xBA\xD0\xB0\xD0\xBA \xD0\xB4\xD0\xB5\xD0\xBB\xD0\xB0?",
      "@[Rob] thanks, got it",
      "G\xC3\xBCnayd\xC4\xB1n! Mesaj\xC4\xB1n\xC4\xB1 ald\xC4\xB1m."};
    static const char* const SENDERS[] = {"Rob", "Alice", "CF01", "Bln_Bot_ZH"};
    if (i < 0 || i >= messageCount(k)) return false;
    m = MessageView();
    m.outbound = i % 3 == 1;
    m.isChannel = true;
    m.kind = m.outbound ? KIND_OUT_CHAN : KIND_INBOUND;
    m.localTime = 1795000000u - (PER_CHAT_CAP - i) * 300u;
    m.senderName = m.outbound ? "" : SENDERS[i % 4];
    m.text = TEXTS[(i * 7) % 6];
    m.heardCount = (uint8_t)(i % 4);
    static const uint8_t PATH[] = {0xAA, 0x12, 0x34};
    m.hops = (uint8_t)(i % 3);
    m.path = PATH;
    m.pathLen = m.hops;   // one-byte hashes
    return true;
  }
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
  static char line[32];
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
      // Run on the open synthetic list (MESSAGES64): profiles a scroll frame.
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
    else if (strcmp(line, "MESSAGES") == 0) push(ScreenId::Messages);
    else if (strcmp(line, "APPS") == 0) _appDrawer.open();
    else if (strcmp(line, "GAME") == 0) {
      if (_stack[_depth - 1] != ScreenId::Game2048) push(ScreenId::Game2048);
      Serial.println("GAME ok");
    }
    else if (strncmp(line, "GAMEFILL ", 9) == 0) {
      _game2048.devFill(atoi(line + 9));
      Serial.println("GAMEFILL ok");
    }
    else if (strcmp(line, "MESSAGES64") == 0) openTestList();
    else if (strncmp(line, "KBD ", 4) == 0 && _storage != nullptr) {
      _storage->save("kbdl", (const uint8_t*)line + 4, (uint8_t)strlen(line + 4));
    }
    else if (strcmp(line, "THREAD100") == 0) {
      _threadSvc = &s_fakeChats;
      _threadKey = channelKey(0);
      push(ScreenId::Thread);
    }
    else if (strcmp(line, "BACK") == 0) pop();
    else if (strcmp(line, "BACKS") == 0) {
      // BACK, timed through the slide.
      lvPortStatsReset();
      pop();
      settle(SLIDE_MS + 100);
      lvPortStatsPrint("BACK");
    }
    else if (strncmp(line, "TAPS ", 5) == 0) {
      // TAP, timed through whatever slide it starts.
      int x = 0, y = 0;
      if (sscanf(line + 5, "%d %d", &x, &y) == 2) {
        lvPortStatsReset();
        lvPortFakeTouch(true, x, y);
        settle(80);
        lvPortFakeTouch(false, x, y);
        settle(SLIDE_MS + 100);
        lvPortStatsPrint("TAP");
      }
    }
    else if (strcmp(line, "NOSLEEP") == 0) _autoOffMs = 0;
    else if (strncmp(line, "AUTOTIME ", 9) == 0 && _app != nullptr) _app->setAutoTimeSync(line[9] == '1');
    else if (strcmp(line, "TIME") == 0 && _app != nullptr) {
      uint32_t now = _app->epochSeconds();
      int city = _app->tzCityIndex();
      int16_t off = _app->tzOffsetMinutes();
      LocalTime u = applyTz(now, 0), l = applyTz(now, off);
      Serial.printf("TIME utc %lu %04d-%02d-%02d %02d:%02d:%02d\n", (unsigned long)now, u.year, u.month,
                    u.day, u.hour, u.minute, u.second);
      Serial.printf("TIME zone %d %s off %d base %d auto %d wifi %d\n", city,
                    city >= 0 ? worldCity(city).name : "fixed", off,
                    city >= 0 ? worldCity(city).baseOffsetMin : off, _app->autoTimeSync() ? 1 : 0,
                    _app->wifiOnline() ? 1 : 0);
      Serial.printf("TIME rtc %s\n", _app->rtcChip() ? _app->rtcChip() : "none");
      Serial.printf("TIME local %04d-%02d-%02d %02d:%02d:%02d\n", l.year, l.month, l.day, l.hour, l.minute,
                    l.second);
    }
    else if (strcmp(line, "DRAWER") == 0) _drawer.open();
    else if (strcmp(line, "TEXT") == 0)
      openTextEntry("Text", "", 64, [](void*, const char*) { return true; }, nullptr);
    else if (strcmp(line, "WIFISCAN") == 0 && _app != nullptr && _app->wifi() != nullptr) {
      _app->wifi()->setEnabled(true);
      _app->wifi()->scan();
    }
    else if (strcmp(line, "WAKE") == 0) {
      // Counts as input even when already awake, so scripted runs never sleep.
      userWake(millis());
      _lastInputMs = millis();
      lv_display_trigger_activity(nullptr);
    }
    else if (strcmp(line, "SCROLLEND") == 0) {
      lv_obj_t* list = lv_obj_get_child(lv_screen_active(), 1);
      if (list != nullptr) lv_obj_scroll_to_y(list, LV_COORD_MAX, LV_ANIM_OFF);
    }
    else if (strcmp(line, "BANNER") == 0) {
      ChatRow row;
      if (_messages != nullptr && chatRowAt(*_messages, 0, row)) showMessageAlert(row.key, MsgAlert::Banner);
    }
    else if (strcmp(line, "MODAL") == 0) showContactsFull(350, 350);
    else if (strcmp(line, "SHEET") == 0) {
      static const char* const ROWS[] = {"Reply", "Resend", "Delete", "Heard Repeats"};
      openSheet(ROWS, 4, nullptr, nullptr);
    }
    else if (strcmp(line, "CONFIRM") == 0) confirm("Delete message?", "It is removed from this device only.", "Delete", nullptr, nullptr);
    else if (strncmp(line, "DRAG ", 5) == 0 || strncmp(line, "DRAGHOLD ", 9) == 0) {
      // "DRAG y1 y2" moves straight down or up at x 160; "DRAG x1 y1 x2 y2"
      // goes anywhere (the lock's slider). Either takes ~200 ms. DRAGHOLD
      // keeps the finger down at the end, for a SHOT of a half-pulled sheet.
      bool hold = line[4] == 'H';
      int a = 0, b = 0, c = 0, d = 0;
      int n = sscanf(line + (hold ? 9 : 5), "%d %d %d %d", &a, &b, &c, &d);
      if (n == 2) {
        d = b;
        b = a;
        a = c = 160;
      }
      if (n == 2 || n == 4) {
        lvPortStatsReset();
        for (int i = 0; i <= 12; i++) {
          lvPortFakeTouch(true, a + (c - a) * i / 12, b + (d - b) * i / 12);
          settle(16);
        }
        if (hold) {
          settle(100);
          continue;
        }
        lvPortFakeTouch(false, c, d);
        // Through a sheet's snap, so the stats cover the whole gesture.
        settle(250);
        lvPortStatsPrint("DRAG");
      }
    }
    else if (strncmp(line, "TAP ", 4) == 0 || strncmp(line, "HOLD ", 5) == 0) {
      bool hold = line[0] == 'H';
      int x = 0, y = 0;
      if (sscanf(line + (hold ? 5 : 4), "%d %d", &x, &y) == 2) {
        lvPortFakeTouch(true, x, y);
        settle(hold ? 800 : 80);
        lvPortFakeTouch(false, x, y);
      }
    }
    else if (strncmp(line, "ROT ", 4) == 0) {
      // Port only: screens keep their landscape layout until rebuilt.
      int q = 0;
      if (sscanf(line + 4, "%d", &q) == 1) {
        bool ok = lvPortSetRotation(q);
        Serial.printf("ROT %d %s %ldx%ld\n", q, ok ? "ok" : "fail", (long)lv_display_get_horizontal_resolution(nullptr),
                      (long)lv_display_get_vertical_resolution(nullptr));
      } else {
        Serial.println("ROT bad");
      }
    }
    else if (strcmp(line, "SHOT") == 0) lvPortDumpFrame(Serial);
    else if (strcmp(line, "WALLPICK") == 0) openWallpaper();
    else if (strcmp(line, "WALLUP") == 0) openWallpaperUpload();
    else if (strcmp(line, "HEAP") == 0) {
      Serial.printf("HEAP internal %u (largest %u, min %u) psram %u\n",
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
    else if (strcmp(line, "LOCK") == 0) {
      sleep(millis());
      wake(millis(), true);
    }
    else if (strncmp(line, "WALL ", 5) == 0 || strcmp(line, "WALLT") == 0) {
      if (line[4] == ' ') setWallpaper(wallpaperFromIndex(atoi(line + 5)));
      else redrawWallpaper();
      Wallpaper::Timing t = wallpaper().timing();
      Serial.printf("WALL %s shown %s %ldx%ld draw %lu blur %lu ms\n", wallpaperName(wallpaper().choice()),
                    wallpaperName(wallpaper().shown()), (long)lv_display_get_horizontal_resolution(nullptr),
                    (long)lv_display_get_vertical_resolution(nullptr), (unsigned long)t.drawMs,
                    (unsigned long)t.blurMs);
      Serial.printf("WALL heap internal %u (largest %u) psram %u\n",
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
    else if (strncmp(line, "WALLSHOW ", 9) == 0) {
      static lv_obj_t* shown = nullptr;
      if (shown != nullptr) lv_obj_delete(shown);
      shown = nullptr;
      if (line[9] != 'o' && wallpaper().has()) {
        shown = lv_image_create(lv_layer_sys());
        lv_obj_set_pos(shown, 0, 0);
        lv_image_set_src(shown, line[9] == '1' ? wallpaper().blurred() : wallpaper().sharp());
      }
      Serial.println(shown != nullptr ? "WALLSHOW on" : "WALLSHOW off");
    }
    else if (strcmp(line, "SD") == 0) {
      SdCard* sd = _app != nullptr ? _app->sdCard() : nullptr;
      static const char* const STATES[] = {"nocard", "inserted", "ready", "unreadable"};
      if (sd == nullptr) {
        Serial.println("SD none");
      } else {
        SdState before = sd->state();
        uint32_t t0 = millis();
        bool ok = sd->mount();
        Serial.printf("SD %s -> %s (%lu ms) total %lu KB free %lu KB\n", STATES[(int)before],
                      STATES[(int)sd->state()], (unsigned long)(millis() - t0),
                      (unsigned long)(ok ? sd->totalBytes() / 1024 : 0), (unsigned long)(ok ? sd->freeBytes() / 1024 : 0));
      }
    }
    else if (strcmp(line, "WALLSAVE") == 0) {
      SdCard* sd = _app != nullptr ? _app->sdCard() : nullptr;
      const lv_image_dsc_t* img = wallpaper().has() ? wallpaper().sharp() : nullptr;
      bool portrait = img != nullptr && img->header.h > img->header.w;
      uint32_t t0 = millis();
      int f = img != nullptr && sd != nullptr && sd->mount() ? sd->openWrite(customWallpaperTmpPath(portrait)) : -1;
      bool ok = f >= 0;
      for (uint32_t off = 0; ok && off < img->data_size; off += 4096) {
        int n = img->data_size - off < 4096 ? (int)(img->data_size - off) : 4096;
        ok = sd->write(f, img->data + off, n) == n;
      }
      if (f >= 0) sd->close(f);
      ok = ok && sd->rename(customWallpaperTmpPath(portrait), customWallpaperPath(portrait));
      wallpaper().customChanged();
      Serial.printf("WALLSAVE %s %s %lu ms\n", customWallpaperPath(portrait), ok ? "ok" : "fail",
                    (unsigned long)(millis() - t0));
    }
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
  _stack[_depth++] = ScreenId::Messages;
  load(_messagesScreen.build(&s_fakeChats, _app, this), LV_SCREEN_LOAD_ANIM_MOVE_LEFT);
}

void TouchShell::soak() {
  lv_mem_monitor_t before, after;
  settle(300);
  lv_mem_monitor(&before);
  ConvoKey key = {};
  ChatRow row;
  if (_messages != nullptr && chatRowAt(*_messages, 0, row)) key = row.key;
  for (int i = 0; i < 50; i++) {
    push(ScreenId::Messages);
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
  static const char* const ROWS[] = {"One", "Two", "Three"};
  for (int i = 0; i < 20; i++) {
    _threadSvc = &s_fakeChats;
    _threadKey = channelKey(0);
    push(ScreenId::Thread);
    settle(SLIDE_MS + 60);
    openSheet(ROWS, 3, nullptr, nullptr);
    settle(50);
    openCompose(_threadKey, "");
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openChatSettings(_threadKey);
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    push(ScreenId::Contacts);
    settle(SLIDE_MS + 60);
    ContactView cv;
    if (_contacts != nullptr && _contacts->contactAt(0, cv)) {
      openContact(cv.pubKey);
      settle(SLIDE_MS + 60);
      pop();
      settle(SLIDE_MS + 60);
    }
    openDiscover();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openContactsSettings();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openMessagesSettings();
    settle(SLIDE_MS + 60);
    openQuickReplies();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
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
  // A finger dragging at ~8 px per 16 ms, through LVGL's input path, then
  // let go so momentum carries on. A list opened at its end (a thread) is
  // dragged down, toward older items.
  lvPortStatsReset();
  bool down = lv_obj_get_scroll_bottom(list) == 0;
  int step = down ? 8 : -8;
  int y = down ? 60 : 180;   // clear of a header or bottom bar
  for (int i = 0; i < 20; i++, y += step) {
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
