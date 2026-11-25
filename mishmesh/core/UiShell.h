#pragma once

#include <stdint.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/MsgNotify.h>
#include <mishmesh/core/MsgTypes.h>

namespace mishmesh {

// The view layer the companion adapter drives. The adapter keeps app state,
// sound and alert policy; a shell owns the screens, input and panel power.
class UiShell {
public:
  virtual ~UiShell() {}

  virtual void loop(uint32_t nowMs) = 0;

  virtual bool isDisplayOn() const = 0;
  virtual void wakeDisplay() = 0;
  virtual void requestSleep() = 0;
  // A wake the user asked for without a navigation key (a dedicated button).
  virtual void userWake(uint32_t nowMs) = 0;
  virtual void requestRender() = 0;
  virtual uint32_t lastInputMs() const = 0;
  virtual bool atHome() const = 0;

  // Never called with MsgAlert::None.
  virtual void showMessageAlert(const ConvoKey& c, MsgAlert how) = 0;
  // Each wakes a dark panel and shows its alert once.
  virtual void showClockAlert(ClockEvent ev) = 0;
  virtual void showContactsFull(uint16_t used, uint16_t max) = 0;

  virtual void setAutoOffMillis(uint32_t ms) = 0;
  virtual void setWakeHomeMillis(uint32_t ms) = 0;
  // Faces left on a bistable panel while it sleeps; other shells ignore them.
  virtual void setSleepScreen(uint8_t) {}
  virtual void setSleepOrientation(uint8_t) {}
};

}  // namespace mishmesh
