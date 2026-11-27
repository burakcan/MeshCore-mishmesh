#pragma once

#ifdef ESP32

#include <stdint.h>

namespace mishmesh {

// Network time over SNTP while WiFi is up. SNTP sets the ESP32 system clock on
// its own, so a board with an I2C RTC chip still has to be told: loop() hands
// back each new time once, for the caller to write into its RTCClock.
class Esp32NtpSync {
public:
  // wanted: online and the clock is set automatically. Returns the epoch
  // seconds of a sync that landed since the last call, else 0.
  uint32_t loop(bool wanted);

private:
  bool _running = false;
};

}  // namespace mishmesh

#endif
