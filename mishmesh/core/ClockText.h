#pragma once

#include <mishmesh/core/ClockService.h>
#include <stddef.h>
#include <stdint.h>

namespace mishmesh {

// The Clock app's wording and readouts, shared by the mono ClockApplet and the
// touch ClockScreen so the two UIs never drift apart.

// "MM:SS.d" under an hour, then "H:MM:SS". Stopwatch readout and laps.
void formatStopwatch(char* out, size_t cap, uint32_t ms);
// "MM:SS" under an hour, then "H:MM:SS".
void formatDurationSecs(char* out, size_t cap, uint32_t secs);
// A countdown rounds up, so it reads 00:00 exactly when the timer fires.
void formatCountdown(char* out, size_t cap, uint32_t ms);

// "Rings in 7h 05m", "Rings in 12m", "Rings now" or "Clock not set"; empty
// while the alarm is off.
void formatAlarmStatus(char* out, size_t cap, uint32_t epochUtc, int16_t tzOffsetMin);

// 12h wheels and editors show hours 1..12 beside AM/PM.
uint8_t hour12(uint8_t hour24);
uint8_t hour24(uint8_t hour12, bool pm);

// "FOCUS", "BREAK" or "LONG BREAK".
const char* pomoPhaseWord(PomoPhase p);

// The Pomodoro settings, in setup order.
enum PomoField : uint8_t { POMO_FOCUS, POMO_SHORT, POMO_LONG, POMO_SET, POMO_FIELD_COUNT };
struct PomoFieldDef {
  const char* label;   // "Short break"
  const char* title;   // the editor's: "Short break min"
  uint8_t min, max;
  bool minutes;
};
const PomoFieldDef& pomoField(int f);
uint8_t pomoFieldValue(int f);
void setPomoFieldValue(int f, uint8_t v);
// "25m", or "4" for the set size.
void formatPomoField(char* out, size_t cap, int f);

// Which day a world city is on next to here: +1 tomorrow, -1 yesterday, 0 today.
int worldCityDayShift(uint32_t epochUtc, int16_t cityOffsetMin, int16_t hereOffsetMin);

// The alert for a fired event: its title, and its detail line (the alarm time,
// the timer length, or empty for Pomodoro).
const char* clockAlertTitle(ClockEvent ev);
void formatClockAlertDetail(char* out, size_t cap, ClockEvent ev, bool fmt12h);

}  // namespace mishmesh
