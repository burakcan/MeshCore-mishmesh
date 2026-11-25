#pragma once

#ifdef MISHMESH_TOUCH_UI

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
  bool atHome() const override { return _home != nullptr && lv_screen_active() == _home; }
  void showMessageAlert(const ConvoKey& c, MsgAlert how) override;
  void showClockAlert(ClockEvent ev) override;
  void showContactsFull(uint16_t used, uint16_t max) override;
  void setAutoOffMillis(uint32_t ms) override { _autoOffMs = ms; }
  void setWakeHomeMillis(uint32_t ms) override { _wakeHomeMs = ms; }

private:
  DisplayDriver* _panel = nullptr;
  AppServices* _app = nullptr;
  MessagesService* _messages = nullptr;
  uint32_t _autoOffMs = 0;
  uint32_t _wakeHomeMs = 0;
  uint32_t _lastInputMs = 0;
  uint32_t _wokeAt = 0;
  uint32_t _sleptAt = 0;
  bool _on = true;

  int _backPin = -1;
  bool _backWasDown = false;
  uint32_t _backPolledAt = 0;

  lv_obj_t* _home = nullptr;
  lv_obj_t* _clock = nullptr;
  lv_obj_t* _date = nullptr;
  lv_obj_t* _status = nullptr;
  lv_obj_t* _bt = nullptr;
  lv_obj_t* _unreadTitle = nullptr;
  lv_obj_t* _unreadPreview = nullptr;
  lv_obj_t* _banner = nullptr;
  lv_obj_t* _modal = nullptr;
  ClockEvent _modalClock = ClockEvent::None;

  void sleep(uint32_t nowMs);
  void wake(uint32_t nowMs, bool user);
  void pollBack(uint32_t nowMs);
  void showSplash();
  void showHome();
  void refreshHome();
  void closeBanner();
  void showModal(const char* title, const char* body, ClockEvent clock);
  void closeModal();
#ifdef MISHMESH_FRAME_PROFILE
  void pollDevSerial();
  void soak(int cycles);
#endif

  static void splashDone(lv_timer_t* t);
  static void homeTick(lv_timer_t* t);
  static void homeDeleted(lv_event_t* e);
  static void bannerTimeout(lv_timer_t* t);
  static void bannerClicked(lv_event_t* e);
  static void modalDismiss(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
