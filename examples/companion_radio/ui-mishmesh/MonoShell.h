#pragma once

// Quarter turns from the joystick's silkscreen to the panel's "up". Zero on a
// board whose stick is mounted square to its display; the variant overrides it
// where it is not. Measured, not guessed - see the Controls setting.
#ifndef MISHMESH_INPUT_MOUNT_ROTATION
  #define MISHMESH_INPUT_MOUNT_ROTATION 0
#endif

#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/UiShell.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/InputSources.h>
#ifdef MISHMESH_HAS_TOUCH
  #include <mishmesh/core/TouchGesture.h>
#endif
#include <mishmesh/applets/HomeApplet.h>
#include <mishmesh/applets/AppMenuApplet.h>
#include <mishmesh/applets/LockApplet.h>
#include <mishmesh/applets/OnboardingApplet.h>

// The button/joystick UI: applets on an AppletHost, drawn through Canvas.
class MonoShell : public mishmesh::UiShell {
public:
  struct Settings {
    uint32_t autoOffMs;
    uint32_t wakeHomeMs;
    uint8_t  sleepScreen;
    uint8_t  sleepOrientation;
    bool     onboarding;   // start in the first-boot wizard instead of home
  };

  // busy runs while a slow panel flush blocks the loop (keeps sound on time).
  void begin(DisplayDriver* display, const mishmesh::AppletContext& ctx,
             const Settings& s, void (*busy)(void*), void* busyCtx);

  void loop(uint32_t nowMs) override { _host->loop(nowMs); }
  bool isDisplayOn() const override { return _host->isDisplayOn(); }
  void wakeDisplay() override { _host->wakeDisplay(); }
  void requestSleep() override { _host->requestSleep(); }
  void userWake(uint32_t nowMs) override { _host->userWake(nowMs); }
  void requestRender() override { _host->requestRender(); }
  uint32_t lastInputMs() const override { return _host->lastInputMs(); }
  bool atHome() const override { return _host->foreground() == _home; }
  void showMessageAlert(const mishmesh::ConvoKey& c, mishmesh::MsgAlert how) override;
  void showClockAlert(mishmesh::ClockEvent ev) override;
  void showContactsFull(uint16_t used, uint16_t max) override;
  void setAutoOffMillis(uint32_t ms) override { _host->setAutoOffMillis(ms); }
  void setWakeHomeMillis(uint32_t ms) override { _host->setWakeHomeMillis(ms); }
  void setSleepScreen(uint8_t s) override { _host->setSleepScreen(s); }
  void setSleepOrientation(uint8_t o) override { _host->setSleepOrientation(o); }
  mishmesh::AppletHost* host() { return _host; }

private:
  mishmesh::AppletHost* _host = nullptr;
  mishmesh::MessagesService* _messages = nullptr;
  mishmesh::HomeApplet* _home = nullptr;
  mishmesh::AppMenuApplet* _menu = nullptr;
  mishmesh::LockApplet* _lock = nullptr;
  mishmesh::OnboardingApplet* _onboard = nullptr;   // first-boot wizard (null after)
#ifdef UI_HAS_JOYSTICK
  mishmesh::DirectionalSource* _joystick = nullptr;
  mishmesh::ButtonGestureSource* _backBtn = nullptr;
#elif defined(MISHMESH_HAS_TOUCH)
  mishmesh::TouchGestureSource* _touch = nullptr;
  mishmesh::ButtonGestureSource* _backBtn = nullptr;
#else
#ifdef UI_HAS_ROTARY_INPUT
  mishmesh::RotarySource* _rotary = nullptr;
  mishmesh::ExistingButtonGestureSource* _pressBtn = nullptr;
#if defined(PIN_BACK_BTN)
  mishmesh::ExistingButtonGestureSource* _backBtn = nullptr;
#endif
#if defined(PIN_USER_BTN)
  mishmesh::ExistingButtonGestureSource* _userBtn = nullptr;
#endif
#else
  mishmesh::ButtonGestureSource* _userBtn = nullptr;
#endif
#endif


  void addInputSources();
  static void onboardingDone(void* self);
};
