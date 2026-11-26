#include <mishmesh/core/ClockText.h>
#include <mishmesh/core/TimeFormat.h>
#include <stdio.h>

namespace mishmesh {

void formatStopwatch(char* out, size_t cap, uint32_t ms) {
  if (ms >= 3600000u)
    snprintf(out, cap, "%u:%02u:%02u", (unsigned)(ms / 3600000u), (unsigned)((ms / 60000u) % 60),
             (unsigned)((ms / 1000u) % 60));
  else
    snprintf(out, cap, "%02u:%02u.%u", (unsigned)(ms / 60000u), (unsigned)((ms / 1000u) % 60),
             (unsigned)((ms / 100u) % 10));
}

void formatDurationSecs(char* out, size_t cap, uint32_t s) {
  if (s >= 3600u)
    snprintf(out, cap, "%u:%02u:%02u", (unsigned)(s / 3600u), (unsigned)((s / 60u) % 60), (unsigned)(s % 60));
  else
    snprintf(out, cap, "%02u:%02u", (unsigned)(s / 60u), (unsigned)(s % 60));
}

void formatCountdown(char* out, size_t cap, uint32_t ms) { formatDurationSecs(out, cap, (ms + 999u) / 1000u); }

void formatAlarmStatus(char* out, size_t cap, uint32_t epochUtc, int16_t tzOffsetMin) {
  ClockService& s = clockService();
  if (cap == 0) return;
  out[0] = '\0';
  if (!s.alarmEnabled()) return;
  int32_t mins = s.alarmMinutesAway(epochUtc, tzOffsetMin);
  if (mins < 0) snprintf(out, cap, "Clock not set");
  else if (mins == 0) snprintf(out, cap, "Rings now");
  else if (mins >= 60) snprintf(out, cap, "Rings in %ldh %02ldm", (long)(mins / 60), (long)(mins % 60));
  else snprintf(out, cap, "Rings in %ldm", (long)mins);
}

uint8_t hour12(uint8_t h24) { return h24 % 12 ? h24 % 12 : 12; }

uint8_t hour24(uint8_t h12, bool pm) { return (uint8_t)(h12 % 12 + (pm ? 12 : 0)); }

const char* pomoPhaseWord(PomoPhase p) {
  switch (p) {
    case PomoPhase::ShortBreak: return "BREAK";
    case PomoPhase::LongBreak: return "LONG BREAK";
    default: return "FOCUS";
  }
}

static const PomoFieldDef POMO_FIELDS[POMO_FIELD_COUNT] = {
  {"Focus", "Focus min", 5, 60, true},
  {"Short break", "Short break min", 1, 30, true},
  {"Long break", "Long break min", 5, 45, true},
  {"Set", "Blocks per set", 2, 8, false},
};

const PomoFieldDef& pomoField(int f) { return POMO_FIELDS[f >= 0 && f < POMO_FIELD_COUNT ? f : 0]; }

uint8_t pomoFieldValue(int f) {
  ClockService& s = clockService();
  switch (f) {
    case POMO_SHORT: return s.pmShortMin();
    case POMO_LONG: return s.pmLongMin();
    case POMO_SET: return s.pmSetCount();
    default: return s.pmFocusMin();
  }
}

void setPomoFieldValue(int f, uint8_t v) {
  ClockService& s = clockService();
  switch (f) {
    case POMO_FOCUS: s.setPmFocusMin(v); break;
    case POMO_SHORT: s.setPmShortMin(v); break;
    case POMO_LONG: s.setPmLongMin(v); break;
    case POMO_SET: s.setPmSetCount(v); break;
  }
}

void formatPomoField(char* out, size_t cap, int f) {
  snprintf(out, cap, pomoField(f).minutes ? "%um" : "%u", (unsigned)pomoFieldValue(f));
}

int worldCityDayShift(uint32_t epochUtc, int16_t cityOffsetMin, int16_t hereOffsetMin) {
  LocalTime city = applyTz(epochUtc, cityOffsetMin);
  LocalTime here = applyTz(epochUtc, hereOffsetMin);
  if (city.day == here.day && city.month == here.month) return 0;
  return cityOffsetMin > hereOffsetMin ? 1 : -1;
}

const char* clockAlertTitle(ClockEvent ev) {
  switch (ev) {
    case ClockEvent::PomodoroBreak: return "Break time";
    case ClockEvent::PomodoroFocus: return "Back to focus";
    case ClockEvent::PomodoroSetDone: return "Set complete!";
    case ClockEvent::AlarmDue: return "Alarm";
    default: return "Timer done";
  }
}

void formatClockAlertDetail(char* out, size_t cap, ClockEvent ev, bool fmt12h) {
  if (cap == 0) return;
  out[0] = '\0';
  ClockService& s = clockService();
  if (ev == ClockEvent::AlarmDue) {
    LocalTime lt{};
    lt.hour = s.alarmHour();
    lt.minute = s.alarmMinute();
    formatClock(out, (uint16_t)cap, lt, fmt12h);
  } else if (ev == ClockEvent::TimerDone) {
    formatDurationSecs(out, cap, s.tmDurationSecs());
  }
}

}  // namespace mishmesh
