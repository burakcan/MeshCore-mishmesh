#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ClockService.h>

namespace mishmesh {

// Exceptional states a status bar shows next to the battery. Both UIs draw
// the same set, in the same order, from this list.
enum class Indicator : uint8_t { Muted, Gps, Bluetooth, Repeater, Alarm, Timer, Pomodoro, Stopwatch, Wifi };

struct IndicatorState {
  Indicator what;
  bool emphasised;   // GPS has a fix / a BLE client is attached / Wi-Fi is joined
};

// Fills out[] nearest-the-battery first; returns how many were written.
int collectIndicators(const AppServices* app, bool muted, const ClockService& clock,
                      IndicatorState* out, int cap);

}  // namespace mishmesh
