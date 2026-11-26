#include <mishmesh/core/ClockRinger.h>
#include <mishmesh/sound/SoundEngine.h>
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {

void playClockRing(sound::SoundEngine* snd, bool alarm) {
  if (snd == nullptr) return;
  ClockService& s = clockService();
  sound::SoundId id = sound::clockToneId(alarm ? s.alarmToneIdx() : s.timerToneIdx());
  uint8_t vol = alarm ? s.alarmVolume() : s.timerVolume();
  if (vol) snd->play(id, (sound::VolumeLevel)vol);
  else snd->play(id);
}

bool ClockRinger::poll(sound::SoundEngine* snd, uint32_t nowMs) {
  if (_kind == ClockEvent::None) return false;
  if (_startedAt == 0) _startedAt = nowMs ? nowMs : 1;
  if (nowMs - _startedAt >= RING_OUT_MS) return false;
  // The longer melodies outlast REBEEP_MS; never restart one mid-tune.
  if (snd != nullptr && !snd->isPlaying() && (_lastRing == 0 || nowMs - _lastRing >= REBEEP_MS)) {
    _lastRing = nowMs ? nowMs : 1;
    playClockRing(snd, _kind == ClockEvent::AlarmDue);
  }
  return true;
}

void ClockRinger::stop(sound::SoundEngine* snd) {
  _kind = ClockEvent::None;
  if (snd != nullptr) snd->stop();
}

}  // namespace mishmesh
