#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "ChatsScreen.h"
#include "LvPort.h"
#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/UiShell.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The LVGL UI for touch panels. Screens are built when shown and deleted when
// left; only the alert layer outlives them.
class TouchShell : public UiShell {
public:
  // panel is the variant's driver for the same LGFX device: it owns panel
  // sleep and the backlight.
  bool begin(lgfx::LGFX_Device* dev, DisplayDriver* panel, const AppletContext& ctx,
             uint32_t autoOffMs, uint32_t wakeHomeMs, int backPin);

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

private:
  enum class ScreenId : uint8_t { Home, Chats, Thread };
  static const int MAX_DEPTH = 4;

  DisplayDriver* _panel = nullptr;
  AppServices* _app = nullptr;
  MessagesService* _messages = nullptr;
  sound::SoundEngine* _sound = nullptr;
  uint32_t _autoOffMs = 0;
  uint32_t _wakeHomeMs = 0;
  uint32_t _lastInputMs = 0;
  uint32_t _wokeAt = 0;
  uint32_t _sleptAt = 0;
  bool _on = true;

  int _backPin = -1;
  lv_group_t* _keys = nullptr;

  ScreenId _stack[MAX_DEPTH];
  int _depth = 0;
  ConvoKey _threadKey = {};
  ChatsScreen _chats;

  lv_obj_t* _screen = nullptr;
  lv_obj_t* _banner = nullptr;
  lv_obj_t* _modal = nullptr;
  ClockEvent _modalClock = ClockEvent::None;

  void sleep(uint32_t nowMs);
  void wake(uint32_t nowMs, bool user);
  void refreshState();
  void focusTop();
  void showSplash();
  void push(ScreenId id);
  void pop();
  void goHome();
  void show(ScreenId id, lv_screen_load_anim_t anim, uint32_t delay = 0);
  void load(lv_obj_t* scr, lv_screen_load_anim_t anim, uint32_t delay = 0);
  lv_obj_t* buildHome();
  lv_obj_t* buildThread();
  void closeBanner();
  void showModal(const char* title, const char* body, ClockEvent clock);
  void closeModal();
#ifdef MISHMESH_FRAME_PROFILE
  void pollDevSerial();
  void openTestList();
  static void testListClicked(lv_event_t* e);
  void soak();
  void fling();
#endif

  static void readBack(lv_indev_t* indev, lv_indev_data_t* data);
  static void stateTick(lv_timer_t* t);
  static void indicatorsChanged(lv_observer_t* o, lv_subject_t* s);
  static void screenBack(lv_event_t* e);
  static void screenDeleted(lv_event_t* e);
  static void openChats(lv_event_t* e);
  static void chatOpened(void* self, const ConvoKey& key);
  static void backFromScreen(void* self);
  static void backClicked(lv_event_t* e);
  static void bannerClicked(lv_event_t* e);
  static void bannerDeleted(lv_event_t* e);
  static void modalDismiss(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
