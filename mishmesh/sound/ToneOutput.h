#pragma once
#include <stdint.h>

namespace mishmesh { namespace sound {

// Volume = PWM duty cycle on the passive piezo (Mute = pin idle).
enum class VolumeLevel : uint8_t { Mute = 0, Low, Mid, High };

// How a note sounds on outputs that can shape it (a speaker); a buzzer
// ignores it.
enum class Voice : uint8_t { Plain = 0, Pluck, Bell, Chip };

// Owns the buzzer pin. Exactly one concrete impl is compiled per firmware env.
struct IToneOutput {
  virtual ~IToneOutput() {}
  virtual void begin() = 0;
  virtual void tone(uint16_t freqHz, VolumeLevel vol) = 0;  // set pitch + volume
  virtual void silence() = 0;
  // Optional, for outputs richer than a buzzer:
  virtual void setVoice(Voice v) { (void)v; }
  // A volume finer than VolumeLevel's four steps, 0..100.
  virtual bool hasFineVolume() const { return false; }
  virtual void setFineVolume(uint8_t pct) { (void)pct; }
  // From the main loop: lets an output do bus work (amp power, codec
  // registers) on the thread that owns the bus.
  virtual void poll(uint32_t nowMs) { (void)nowMs; }
};

// Provided by the platform output .cpp linked into the firmware (device-only).
IToneOutput* defaultToneOutput();

}}  // namespace mishmesh::sound
