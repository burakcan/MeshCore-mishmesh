#pragma once

#include <mishmesh/core/ClockService.h>
#include <stdint.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

// Plays the alarm tune (the alarm) or the timer tune (timer and Pomodoro) at
// that ring's volume: a fixed level rings through Mute, 0 follows the system.
void playClockRing(sound::SoundEngine* snd, bool alarm);

// Rings a fired clock event while its alert is up: the tune again every
// REBEEP_MS, never over one still playing, until RING_OUT_MS so a forgotten
// alarm does not chirp all day. Both clock alerts (mono and touch) drive one.
class ClockRinger {
public:
  static const uint32_t REBEEP_MS = 4000;
  static const uint32_t RING_OUT_MS = 60000;

  void start(ClockEvent kind) {
    _kind = kind;
    _startedAt = 0;
    _lastRing = 0;
  }
  // Call while the alert shows; false once it has rung out and should close.
  bool poll(sound::SoundEngine* snd, uint32_t nowMs);
  void stop(sound::SoundEngine* snd);
  ClockEvent kind() const { return _kind; }

private:
  ClockEvent _kind = ClockEvent::None;
  uint32_t _startedAt = 0;   // 0 => stamp on the first poll
  uint32_t _lastRing = 0;
};

}  // namespace mishmesh
