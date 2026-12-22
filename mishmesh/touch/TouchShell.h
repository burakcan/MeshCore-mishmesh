#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "AboutScreen.h"
#include "AdvertScreen.h"
#include "AdvertSettingsScreen.h"
#include "AirtimeScreen.h"
#include "AppDrawer.h"
#include "BatterySettingsScreen.h"
#include "ChatSettingsScreen.h"
#include "CityPickerScreen.h"
#include "ClockScreen.h"
#include "Game2048Screen.h"
#include "ClockSettingsScreen.h"
#include "ComposeScreen.h"
#include "ContactDetailScreen.h"
#include "ContactPickerScreen.h"
#include "ContactsScreen.h"
#include "ContactsSettingsScreen.h"
#include "DiscoverScreen.h"
#include "DisplaySettingsScreen.h"
#include "ExperimentalSettingsScreen.h"
#include "HomeSettingsScreen.h"
#include "JoinChannelScreen.h"
#include "LockScreen.h"
#include "LoginScreen.h"
#include "RemoteScreens.h"
#include "RepeaterScreen.h"
#include "SetupScreen.h"
#include "WifiScreen.h"
#include "Drawer.h"
#include "MessagesScreen.h"
#include "MessagesSettingsScreen.h"
#include "Nav.h"
#include "PathScreen.h"
#include "PomodoroSetupScreen.h"
#include "QuickRepliesScreen.h"
#include "RadioSettingsScreen.h"
#include "SettingsScreen.h"
#include "ShareScreen.h"
#include "SystemInfoScreen.h"
#include "TelemetryScreen.h"
#include "TextEntryScreen.h"
#include "ThreadScreen.h"
#include "WallpaperScreen.h"
#include "WallpaperUploadScreen.h"
#include "WheelScreen.h"
#include "LvPort.h"
#include "Wallpaper.h"
#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ClockRinger.h>
#include <mishmesh/core/UiShell.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The LVGL UI for touch panels. Screens are built when shown and deleted when
// left, except a thread kept alive under Compose, Path or its settings. The
// status bar and both drawers are built once at the bottom of the top layer,
// so they stay over every screen and under alerts, banners and sheets.
class TouchShell : public UiShell, private Nav, private Drawer::Host, private AppDrawer::Host,
                   private LockScreen::Host {
public:
  // panel is the variant's driver for the same LGFX device: it owns panel
  // sleep and the backlight. setup starts in the first-boot steps.
  bool begin(lgfx::LGFX_Device* dev, DisplayDriver* panel, const AppletContext& ctx,
             uint32_t autoOffMs, uint32_t wakeHomeMs, int backPin, bool setup);

  void loop(uint32_t nowMs) override;
  bool isDisplayOn() const override { return _on; }
  void wakeDisplay() override;
  void requestSleep() override { sleep(millis()); }
  void userWake(uint32_t nowMs) override;
  void requestRender() override;
  uint32_t lastInputMs() const override { return _lastInputMs; }
  bool atHome() const override { return _depth == 1; }
  void showMessageAlert(const ConvoKey& c, MsgAlert how) override;
  void showClockAlert(ClockEvent ev) override;
  void showContactsFull(uint16_t used, uint16_t max) override;
  void setAutoOffMillis(uint32_t ms) override { _autoOffMs = ms; }
  void setWakeHomeMillis(uint32_t ms) override { _wakeHomeMs = ms; }
#ifdef MISHMESH_TOUCH_ROTATION
  void setRotation(int quarters) override;
#endif

private:
  enum class ScreenId : uint8_t {
    Home, Messages, Thread, Compose, Path, ChatSettings, MessagesSettings, Share, QuickReplies, TextEntry,
    Contacts, ContactDetail, Telemetry, Discover, ContactsSettings, Wifi, Clock, ClockSettings, PomodoroSetup, Wheel,
    CityPicker, Settings, DisplaySettings, HomeSettings, BatterySettings, AdvertSettings, Radio,
    Experimental, SystemInfo, Game2048, Wallpaper, WallpaperUpload,
    ContactPicker, JoinChannel, Login, Repeater, RemoteStatus, RemoteConsole, RemoteFields, RemoteRadio, RemoteAcl,
    RemoteRegions, RemoteIdentity, RemoteNeighbors, Advert, Airtime, About, Setup
  };
  static const int MAX_DEPTH = 10;
  static const uint32_t SLIDE_MS = 220;
  // Messages are 160 bytes; a written-out path is longer.
  static const int TEXT_ENTRY_MAX = 63 * 3;

  DisplayDriver* _panel = nullptr;
  AppServices* _app = nullptr;
  MessagesService* _messages = nullptr;
  ContactsService* _contacts = nullptr;
  sound::SoundEngine* _sound = nullptr;
  AppletStorage* _storage = nullptr;
  uint32_t _autoOffMs = 0;
  uint32_t _wakeHomeMs = 0;
  uint32_t _lastInputMs = 0;
  uint32_t _wokeAt = 0;
  uint32_t _sleptAt = 0;
  bool _on = true;

  int _backPin = -1;
  lv_group_t* _keys = nullptr;

  ScreenId _stack[MAX_DEPTH];
  // A screen pushed over with keepBelow stays alive here until it is shown again.
  lv_obj_t* _kept[MAX_DEPTH] = {};
  int _depth = 0;
  ConvoKey _threadKey = {};
  ConvoKey _targetKey = {};   // Compose and Path
  char _composeSeed[48] = {0};
  int _pathIndex = 0;
  MessagesService* _threadSvc = nullptr;   // dev builds: a synthetic thread
  MessagesService* _chatSvc = nullptr;     // what the open thread reads
  Drawer _drawer;
  lv_obj_t* _drawerScrim = nullptr;   // while the drawer is open
  AppDrawer _appDrawer;
  lv_obj_t* _appDrawerScrim = nullptr;
  bool _backToDrawer = false;   // the open app came from the app drawer
  lv_obj_t* _bar = nullptr;
  // The bar's left side: the node name on Home, which has the big clock,
  // the time everywhere else.
  lv_obj_t* _barName = nullptr;
  lv_obj_t* _barTime = nullptr;
  lv_obj_t* _barIcons = nullptr;
  lv_obj_t* _barBattery = nullptr;
  // The bar takes the on-image ink while it lies on Home's wallpaper, which
  // a sheet coming far enough over it ends.
  bool _barOnImage = false;
  int32_t _drawerOffset = 0;
  int32_t _appOffset = 0;
  int32_t _appHeight = 0;
  MessagesScreen _messagesScreen;
  ThreadScreen _thread;
  ComposeScreen _compose;
  PathScreen _path;
  ChatSettingsScreen _chatSettings;
  MessagesSettingsScreen _messagesSettings;
  ShareScreen _share;
  QuickRepliesScreen _quickReplies;
  TextEntryScreen _textEntry;
  ContactsScreen _contactsScreen;
  ContactDetailScreen _contactDetail;
  TelemetryScreen _telemetry;
  DiscoverScreen _discover;
  WifiScreen _wifi;
  ContactsSettingsScreen _contactsSettings;
  ClockScreen _clock;
  Game2048Screen _game2048;
  ClockSettingsScreen _clockSettings;
  PomodoroSetupScreen _pomodoroSetup;
  WheelScreen _wheel;
  CityPickerScreen _cityPicker;
  SettingsScreen _settings;
  DisplaySettingsScreen _displaySettings;
  HomeSettingsScreen _homeSettings;
  BatterySettingsScreen _batterySettings;
  AdvertSettingsScreen _advertSettings;
  RadioSettingsScreen _radio;
  ExperimentalSettingsScreen _experimental;
  SystemInfoScreen _systemInfo;
  WallpaperScreen _wallpaperScreen;
  WallpaperUploadScreen _wallpaperUpload;
  ContactPickerScreen _contactPicker;
  JoinChannelScreen _joinChannel;
  LoginScreen _login;
  RepeaterScreen _repeater;
  RemoteStatusScreen _remoteStatus;
  RemoteConsoleScreen _remoteConsole;
  RemoteFieldsScreen _remoteFields;
  RemoteRadioScreen _remoteRadio;
  RemoteAclScreen _remoteAcl;
  RemoteRegionsScreen _remoteRegions;
  RemoteIdentityScreen _remoteIdentity;
  RemoteNeighborsScreen _remoteNeighbors;
  AdvertScreen _advert;
  AirtimeScreen _airtime;
  AboutScreen _about;
  SetupScreen _setup;
  LockScreen _lock;
  // What the next Wheel and CityPicker screens show and report to.
  struct {
    char title[24];
    Nav::WheelColumn cols[WheelScreen::MAX_COLUMNS];
    int n;
    WheelFn done;
    void* ctx;
  } _wheelSpec = {};
  struct {
    char title[24];
    CityMarkFn marked;
    CityFn pick;
    void* ctx;
  } _citySpec = {};
  struct {
    char title[24];
    ContactKind kind;
    ContactFn pick;
    void* ctx;
  } _pickSpec = {};
  // The contact whose detail, login or management screens are open.
  uint8_t _contactKey[PUBKEY_LEN] = {};
  char _threadName[33] = {0};
  // What the next TextEntry screen shows and reports to.
  struct {
    char title[24];
    char initial[TEXT_ENTRY_MAX + 1];
    int maxBytes;
    TextFn done;
    void* ctx;
    bool number;
  } _text = {};

  lv_obj_t* _screen = nullptr;
  lv_obj_t* _banner = nullptr;
  ConvoKey _bannerKey = {};
  lv_obj_t* _toast = nullptr;
  bool _replace = false;
  lv_obj_t* _modal = nullptr;
  ClockEvent _modalClock = ClockEvent::None;
  ClockRinger _ringer;
  ConfirmFn _confirmFn = nullptr;
  void* _confirmCtx = nullptr;
  lv_obj_t* _sheet = nullptr;
  PickFn _sheetPick = nullptr;
  void* _sheetCtx = nullptr;
#ifdef MISHMESH_TOUCH_ROTATION
  int _rotApplied = 0;   // what the panel is turned to; the pref can run ahead
  bool _rotQueued = false;
  static void applyRotation(void* self);
  void rotationFailed();
#endif

  // Redraws block the loop, so they run under a busy cover.
  void redrawWallpaper();
  static void wallpaperResized(void* self);
  bool _wallQueued = false;
  bool _wallPending = false;   // a card came back while nothing showed the wallpaper

  void sleep(uint32_t nowMs);
  void wake(uint32_t nowMs, bool user);
  void refreshState();
  void focusTop();
  void showSplash(bool setup);
  bool inSetup() const { return _depth > 1 && _stack[1] == ScreenId::Setup; }
  void buildBar();
  void showBar(bool shown);
  // refit: judge the bar against the picture again even if nothing else changed.
  void barInk(bool refit = false);
  void fitInk();
  void hideUnderSheets();
  void fillIndicators();
  void push(ScreenId id, bool keepBelow = false);
  void pop();
  void leaving(ScreenId id);
  void goHome();
  lv_obj_t* build(ScreenId id);
  void show(ScreenId id, lv_screen_load_anim_t anim, uint32_t delay = 0, bool deleteOld = true);
  void load(lv_obj_t* scr, lv_screen_load_anim_t anim, uint32_t delay = 0, bool fresh = true,
            bool deleteOld = true);
  bool keepOnWake(ScreenId id) const;
  lv_obj_t* buildHome();
  void pressTarget(lv_obj_t* obj, lv_event_cb_t onClick);
  bool pulled() const;
  void closeBanner();
  void jumpToChat(const ConvoKey& k);
  void showModal(const char* title, const char* body, ClockEvent clock, const char* action = nullptr);
  void closeModal();
  void closeSheet();
  void unlocked() override {
    showBar(true);
    focusTop();
    _wallpaperUpload.resume();
  }
  void lockBack() override { sleep(millis()); }

  void back(int levels = 1) override;
  void replace() override { _replace = true; }
  void drawerOpened(lv_obj_t* scrim) override;
  void drawerClosed() override;
  void drawerMoved(int32_t offset) override;
  void appDrawerOpened(lv_obj_t* scrim) override;
  void appDrawerClosed() override;
  void appDrawerMoved(int32_t offset, int32_t height) override;
  void launchApp(apps::App app) override;
  void themeChanged() override;
  void changed() override { refreshState(); }
  void alert(const char* title, const char* body) override;
  void toast(const char* text) override;
  void openCompose(const ConvoKey& k, const char* seed) override;
  void openPath(const ConvoKey& k, int msgIndex) override;
  void openSheet(const char* const* rows, int n, PickFn pick, void* ctx, int checked = -1) override;
  void openChatSettings(const ConvoKey& k) override;
  void openMessagesSettings() override;
  void openShare(const ConvoKey& k) override;
  void openQuickReplies() override;
  void openTextEntry(const char* title, const char* initial, int maxBytes, TextFn done, void* ctx,
                     bool number = false) override;
  void openChat(const ConvoKey& k, const char* name) override;
  void openContact(const uint8_t* pubKey) override;
  void openTelemetry(const uint8_t* pubKey) override;
  void openServer(const uint8_t* pubKey) override;
  void openRepeater(const uint8_t* pubKey) override;
  void openRemote(RemotePage page, int section = 0) override;
  void openContactPicker(const char* title, ContactKind kind, ContactFn pick, void* ctx) override;
  void openJoinChannel() override;
  void setupDone() override;
  void openDiscover() override { push(ScreenId::Discover); }
  // Also the drawer's: its panel closes under the new screen.
  void openWifi() override {
    _drawer.closeNow();
    push(ScreenId::Wifi);
  }
  void openContactsSettings() override { push(ScreenId::ContactsSettings); }
  void openWheel(const char* title, const WheelColumn* cols, int n, WheelFn done, void* ctx) override;
  void openCityPicker(const char* title, CityMarkFn marked, CityFn pick, void* ctx) override;
  void openClockSettings() override { push(ScreenId::ClockSettings); }
  void openPomodoroSetup() override { push(ScreenId::PomodoroSetup); }
  void openSettingsSection(SettingsSection s) override;
  void applyTheme() override { themeChanged(); }
  void openWallpaper() override { push(ScreenId::Wallpaper); }
  void setWallpaper(WallpaperChoice c) override;
  void openWallpaperUpload() override { push(ScreenId::WallpaperUpload); }
  void confirm(const char* title, const char* body, const char* action, ConfirmFn fn,
               void* ctx) override;
#ifdef MISHMESH_FRAME_PROFILE
  void pollDevSerial();
  bool devOpen(const char* line);
  bool devInput(const char* line);
  bool devProbe(const char* line);
  bool devWallpaper(const char* line);
  void openTestList();
  void soak();
  void fling();
#endif

  static void readBack(lv_indev_t* indev, lv_indev_data_t* data);
  static void stateTick(lv_timer_t* t);
  static void indicatorsChanged(lv_observer_t* o, lv_subject_t* s);
  static void screenBack(lv_event_t* e);
  static void screenDeleted(lv_event_t* e);
  static void openMessages(lv_event_t* e);
  static void openApps(lv_event_t* e);
  static void shortcutClicked(lv_event_t* e);
  void openApp(apps::App app);
  static void backClicked(lv_event_t* e);
  static void bannerClicked(lv_event_t* e);
  static void bannerBack(lv_event_t* e);
  static void bannerDeleted(lv_event_t* e);
  static void toastDeleted(lv_event_t* e);
  static void topResized(lv_event_t* e);
  static void modalDismiss(lv_event_t* e);
  static void confirmClicked(lv_event_t* e);
  static void sheetRowClicked(lv_event_t* e);
  static void sheetDismiss(lv_event_t* e);
  static void sheetDeleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
