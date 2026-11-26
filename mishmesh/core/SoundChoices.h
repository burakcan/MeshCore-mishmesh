#pragma once

#include <stdint.h>
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {

// The rows of a ringtone picker and the stored byte each one means.
//  Global: the tones, then Silent (these are the defaults, so no "Default").
//  Chat:   Default, the tones, Silent.
//  Clock:  the clock tunes; the stored byte is the row.
struct SoundChoices {
  enum Mode : uint8_t { Global, Chat, Clock };
  Mode mode;
  bool channel;   // Global/Chat: channel tones; Clock: alarm rather than timer
  SoundChoices(Mode m = Global, bool ch = false) : mode(m), channel(ch) {}
  int count() const;
  uint8_t encodedAt(int row) const;
  int rowOf(uint8_t encoded) const;
  const char* label(int row) const;
};

}  // namespace mishmesh
