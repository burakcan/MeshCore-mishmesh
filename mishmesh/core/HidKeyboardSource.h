#pragma once

#include <atomic>
#include <mishmesh/core/InputSource.h>

namespace mishmesh {

// Input from a HID keyboard, whatever carries it. The transport hands over raw
// keyboard reports from its own task; they are decoded in poll(), on the UI loop.
// US layout.
class HidKeyboardSource : public InputSource {
public:
  typedef uint32_t (*Clock)();
  explicit HidKeyboardSource(Clock clock) : _clock(clock) {}

  // Transport task. Accepts the 8-byte boot report and the 7-byte form without
  // the reserved byte; any other length (media keys and the like) is ignored.
  void onReport(const uint8_t* data, uint16_t len);
  void onDisconnect() { _forget.store(true); }   // no release report is coming

  bool poll(InputReport& out) override;
  void setRepeatMask(uint16_t mask) override { _repeatMask = mask; _repeatKey = 0; }
  uint16_t heldMask() const override;

private:
  static const uint32_t REPEAT_DELAY_MS = 450;
  static const uint32_t REPEAT_INTERVAL_MS = 60;
  static const uint8_t KEYS = 6;
  static const uint8_t QUEUE = 64;   // power of two, the indices wrap freely; outlasts an e-ink refresh

  struct Report { uint8_t mods; uint8_t keys[KEYS]; };

  Clock _clock;
  Report _queue[QUEUE];
  std::atomic<uint8_t> _head{0};     // written by the transport task
  std::atomic<uint8_t> _tail{0};     // written by poll()
  std::atomic<bool> _forget{false};  // the key state is no longer known

  Report _now = {};
  uint8_t _fresh[KEYS] = {};         // pressed in _now, not reported yet
  uint8_t _freshCount = 0;
  bool _caps = false;
  uint16_t _repeatMask = 0;
  uint8_t _repeatKey = 0;
  uint32_t _nextRepeat = 0;

  static InputEvent eventFor(uint8_t usage);
  bool decode(uint8_t usage, InputReport& out) const;
  void take(const Report& r);
};

}  // namespace mishmesh
