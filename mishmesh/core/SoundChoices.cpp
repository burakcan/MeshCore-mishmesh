#include "SoundChoices.h"

namespace mishmesh {

int SoundChoices::count() const {
  if (mode == Clock) return sound::clockToneCount();
  return sound::notifyToneCount() + (mode == Chat ? 2 : 1);
}

uint8_t SoundChoices::encodedAt(int row) const {
  if (mode == Clock) return (uint8_t)row;
  int n = sound::notifyToneCount();
  if (mode == Chat) {
    if (row == 0) return sound::NOTIFY_TONE_DEFAULT;
    if (row >= 1 && row <= n) return (uint8_t)(sound::NOTIFY_TONE_BASE + (row - 1));
    return sound::NOTIFY_TONE_SILENT;
  }
  if (row >= 0 && row < n) return (uint8_t)(sound::NOTIFY_TONE_BASE + row);
  return sound::NOTIFY_TONE_SILENT;
}

int SoundChoices::rowOf(uint8_t e) const {
  if (mode == Clock) return e < sound::clockToneCount() ? e : 0;
  int n = sound::notifyToneCount();
  if (e == sound::NOTIFY_TONE_SILENT) return count() - 1;
  if (e == sound::NOTIFY_TONE_DEFAULT) {
    if (mode == Chat) return 0;
    // Unset global: mark the firmware default tone.
    sound::SoundId def = sound::notifyTypeDefault(channel);
    for (int i = 0; i < n; i++)
      if (sound::notifyToneId(i) == def) return i;
    return 0;
  }
  int i = (int)e - sound::NOTIFY_TONE_BASE;
  if (i < 0 || i >= n) return 0;
  return mode == Chat ? i + 1 : i;
}

const char* SoundChoices::label(int row) const {
  if (mode == Clock) return sound::clockToneName(row);
  uint8_t e = encodedAt(row);
  if (e == sound::NOTIFY_TONE_DEFAULT && mode == Chat) return "Default";
  if (e == sound::NOTIFY_TONE_SILENT) return "Silent";
  return sound::notifyToneName((int)e - sound::NOTIFY_TONE_BASE);
}

}  // namespace mishmesh
