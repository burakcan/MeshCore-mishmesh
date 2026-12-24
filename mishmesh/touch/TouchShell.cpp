#ifdef MISHMESH_TOUCH_UI

#include "TouchShell.h"
#include "Glance.h"
#include "ScreenSlide.h"
#include "State.h"
#include "Theme.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <Arduino.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ClockText.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/SoundEngine.h>

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

static const uint32_t SPLASH_MS = 800;
static const int DOCK_ICON = 48;
static const int DOCK_GLYPH = 24;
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
  _bar.begin();
  // The app drawer sits lowest on the top layer, under quick settings and
  // the status bar, which are built after it.
  _appDrawer.begin(this);
  _drawer.begin(_bar.root(), _app, _sound, _panel, this);

  // Back is a one-key keypad. LVGL sends its ESC as LV_EVENT_CANCEL to the
  // focused object: the modal, else a sheet, else the banner, else the screen.
  _keys = lv_group_create();
  _overlays.begin(_keys, this);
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
  if (_ringing != ClockEvent::None && !_ringer.poll(_sound, nowMs)) _overlays.closeDialog();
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
    _overlays.leaveScreen();
    _lock.show(this, _sound);
    // The lock has a bar of its own; nothing pulls the drawer over it.
    _bar.show(false);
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
  lv_obj_t* top = _overlays.top();
  if (top == nullptr)
    top = _lock.shown() ? _lock.root() : _drawerScrim ? _drawerScrim : _appDrawerScrim ? _appDrawerScrim : _screen;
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
  lv_obj_fade_in(_bar.root(), SLIDE_MS, wait);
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
  _bar.setInk(onImage, refit);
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
    _overlays.leaveScreen();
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
void TouchShell::openTextEntry(const char* title, const char* initial, int maxBytes, TextFn done, void* ctx,
                               bool number) {
  snprintf(_text.title, sizeof(_text.title), "%s", title);
  snprintf(_text.initial, sizeof(_text.initial), "%s", initial ? initial : "");
  _text.maxBytes = maxBytes < TEXT_ENTRY_MAX ? maxBytes : TEXT_ENTRY_MAX;
  _text.done = done;
  _text.ctx = ctx;
  _text.number = number;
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
  screens[(int)page]->begin(_contacts, _app, _contactKey);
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

void TouchShell::alert(const char* title, const char* body) { _overlays.alert(title, body); }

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

lv_obj_t* TouchShell::build(ScreenId id) {
  switch (id) {
    case ScreenId::Home: return buildHome();
    case ScreenId::Messages: return _messagesScreen.build(_messages, _app, this);
    case ScreenId::Thread:
      _chatSvc = _threadSvc ? _threadSvc : _messages;
      _threadSvc = nullptr;
      return _thread.build(_chatSvc, _app, this, _threadKey, _threadName[0] ? _threadName : nullptr);
    case ScreenId::Compose: return _compose.build(_chatSvc, _app, _storage, this, _targetKey, _composeSeed);
    case ScreenId::Path: return _path.build(_chatSvc, this, _targetKey, _pathIndex);
    case ScreenId::ChatSettings: return _chatSettings.build(_chatSvc, _app, _sound, this, _targetKey);
    case ScreenId::MessagesSettings: return _messagesSettings.build(_messages, _app, _sound, this);
    case ScreenId::Share: return _share.build(_chatSvc, this, _targetKey);
    case ScreenId::QuickReplies: return _quickReplies.build(this);
    case ScreenId::Contacts: return _contactsScreen.build(_contacts, _app, this);
    case ScreenId::ContactDetail: return _contactDetail.build(_contacts, _app, this, _contactKey);
    case ScreenId::Telemetry: {
      ContactView v;
      bool known = findContact(_contacts, _contactKey, 6, v);
      return _telemetry.build(_contacts, this, _contactKey, known ? v.name : "Telemetry");
    }
    case ScreenId::ContactPicker:
      return _contactPicker.build(_contacts, _app, this, _pickSpec.title, _pickSpec.kind, _pickSpec.pick, _pickSpec.ctx);
    case ScreenId::JoinChannel: return _joinChannel.build(_messages, this);
    case ScreenId::Login: {
      ContactView v = {};
      v.name = "";
      findContact(_contacts, _contactKey, 6, v);
      v.pubKey = _contactKey;
      return _login.build(_contacts, _storage, this, v);
    }
    case ScreenId::Repeater: return _repeater.build(_contacts, _app, this, _contactKey);
    case ScreenId::RemoteStatus: return _remoteStatus.build(this);
    case ScreenId::RemoteConsole: return _remoteConsole.build(this);
    case ScreenId::RemoteFields: return _remoteFields.build(this);
    case ScreenId::RemoteRadio: return _remoteRadio.build(this);
    case ScreenId::RemoteAcl: return _remoteAcl.build(this);
    case ScreenId::RemoteRegions: return _remoteRegions.build(this);
    case ScreenId::RemoteIdentity: return _remoteIdentity.build(this);
    case ScreenId::RemoteNeighbors: return _remoteNeighbors.build(this);
    case ScreenId::Advert: return _advert.build(_contacts, _app, this);
    case ScreenId::Airtime: return _airtime.build(_app, this);
    case ScreenId::About: return _about.build(_app, this);
    case ScreenId::Setup: return _setup.build(this);
    case ScreenId::Discover: return _discover.build(_contacts, _app, this);
    case ScreenId::Wifi: return _wifi.build(_app, this);
    case ScreenId::ContactsSettings: return _contactsSettings.build(_contacts, this);
    case ScreenId::Settings: return _settings.build(_app, this);
    case ScreenId::DisplaySettings: return _displaySettings.build(_app, _panel, this);
    case ScreenId::HomeSettings: return _homeSettings.build(this);
    case ScreenId::BatterySettings: return _batterySettings.build(_app, this);
    case ScreenId::AdvertSettings: return _advertSettings.build(_app, this);
    case ScreenId::Radio: return _radio.build(_app, this);
    case ScreenId::Experimental: return _experimental.build(_app, this);
    case ScreenId::SystemInfo: return _systemInfo.build(_app, this);
    case ScreenId::Wallpaper: return _wallpaperScreen.build(this);
    case ScreenId::WallpaperUpload: return _wallpaperUpload.build(_app, this);
    case ScreenId::Game2048: return _game2048.build(_storage, this);
    case ScreenId::Clock: return _clock.build(_app, _sound, this);
    case ScreenId::ClockSettings: return _clockSettings.build(_app, _sound, this);
    case ScreenId::PomodoroSetup: return _pomodoroSetup.build(this);
    case ScreenId::Wheel:
      return _wheel.build(this, _wheelSpec.title, _wheelSpec.cols, _wheelSpec.n, _wheelSpec.done, _wheelSpec.ctx);
    case ScreenId::CityPicker:
      return _cityPicker.build(this, _citySpec.title, _citySpec.marked, _citySpec.pick, _citySpec.ctx);
    case ScreenId::TextEntry:
      return _textEntry.build(_storage, this, _text.title, _text.initial, _text.maxBytes, _text.done, _text.ctx,
                             _text.number);
  }
  return nullptr;
}

void TouchShell::show(ScreenId id, lv_screen_load_anim_t anim, uint32_t delay, bool deleteOld) {
  _overlays.leaveScreen();
  lv_obj_t* scr = build(id);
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
  if (_depth == 1) _bar.showName(_app ? _app->nodeName() : "");
  else _bar.showTime();
  barInk();
  uint32_t time = anim == LV_SCREEN_LOAD_ANIM_NONE ? 0 : SLIDE_MS;
  bool slides = anim != LV_SCREEN_LOAD_ANIM_NONE && anim != LV_SCREEN_LOAD_ANIM_FADE_IN;
  if (slides) screenSlidePrepare(scr);
  lv_screen_load_anim(scr, anim, time, delay, deleteOld);
}

void TouchShell::screenBack(lv_event_t* e) { ((TouchShell*)lv_event_get_user_data(e))->pop(); }

void TouchShell::screenDeleted(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  // A newer screen is usually up already while this one slides out.
  if (self->_screen == lv_event_get_target(e)) self->_screen = nullptr;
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

  glanceClock(scr, theme::space(3));
  lv_obj_t* unread = tappableCard(scr, openMessages, this);
  glanceUnread(unread, theme::space(5), theme::space(4));
  _drawer.pullFrom(unread);
  _appDrawer.pullFrom(unread);
  lv_obj_add_event_cb(unread, slidOff, LV_EVENT_PRESSING, nullptr);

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

void TouchShell::drawerMoved(int32_t offset, int32_t height) {
  _drawerOffset = offset;
  _drawerHeight = height;
  sheetsMoved();
}

void TouchShell::sheetsMoved() {
  hideUnderSheets();
  barInk();
  uint8_t quick = pull::scrimOpa(_drawerOffset, _drawerHeight, LV_OPA_COVER);
  uint8_t apps = pull::scrimOpa(_appOffset, _appHeight, LV_OPA_COVER);
  _bar.fadeHint(LV_OPA_COVER - (quick > apps ? quick : apps));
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
  _appOffset = offset;
  _appHeight = height;
  sheetsMoved();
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

void TouchShell::showMessageAlert(const ConvoKey& c, MsgAlert how) {
  if (how == MsgAlert::WakeAndBanner) wake(millis(), false);
  refreshState();
  if (how == MsgAlert::Bubble || _messages == nullptr) return;

  ChatRow row;
  bool found = findChat(*_messages, c, row);
  char preview[PREVIEW_LEN];
  formatMentions(found ? row.preview : "", preview, sizeof(preview));

  _overlays.showBanner(c, found ? row.name : "New message", preview);
}

// Opens the chat it is about, unless the lock or the first-boot setup is up.
void TouchShell::bannerTapped(const ConvoKey& k) {
  if (_lock.shown() || inSetup()) return;
  _drawer.closeNow();
  jumpToChat(k);
}

void TouchShell::topResized(lv_event_t* e) {
  TouchShell* self = (TouchShell*)lv_event_get_user_data(e);
  self->_overlays.resized();
  // A rotation: the wallpaper is drawn again for the new shape.
  if (wallpaper().choice() != WallpaperChoice::None && !self->_wallQueued &&
      lv_async_call(wallpaperResized, self) == LV_RESULT_OK)
    self->_wallQueued = true;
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

void TouchShell::showClockAlert(ClockEvent ev) {
  wake(millis(), false);
  char detail[16];
  formatClockAlertDetail(detail, sizeof(detail), ev, _app != nullptr && _app->timeFormat12h());
  _overlays.alert(clockAlertTitle(ev), detail);
  _ringing = ev;
  _ringer.start(ev);
}

void TouchShell::dialogClosed() {
  if (_ringing == ClockEvent::None) return;
  _ringing = ClockEvent::None;
  clockService().acknowledge();
  _ringer.stop(_sound);
}

void TouchShell::showContactsFull(uint16_t used, uint16_t max) {
  char body[48];
  snprintf(body, sizeof(body), "%u of %u used. New contacts are not added.", (unsigned)used, (unsigned)max);
  wake(millis(), false);
  _overlays.alert("Contacts full", body);
}

}  // namespace touch
}  // namespace mishmesh

#endif
