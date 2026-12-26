#include <mishmesh/core/HidKeyboardSource.h>
#include <string.h>

namespace mishmesh {

// HID keyboard usage ids.
enum : uint8_t {
  KEY_ROLLOVER = 0x01, KEY_A = 0x04, KEY_Z = 0x1D, KEY_ENTER = 0x28, KEY_ESC = 0x29,
  KEY_CAPS = 0x39, KEY_RIGHT = 0x4F, KEY_LEFT = 0x50, KEY_DOWN = 0x51, KEY_UP = 0x52,
  KEYPAD_FIRST = 0x54, KEYPAD_ENTER = 0x58, KEYPAD_LAST = 0x63,
};
static const uint8_t MOD_SHIFT = 0x22;

// Usages from '1' (0x1E) to '/' (0x38); 0 types nothing.
static const uint8_t KEY_SYMBOLS = 0x1E;
static const char PLAIN[]   = "1234567890\n\0\b\0 -=[]\\#;'`,./";
static const char SHIFTED[] = "!@#$%^&*()\n\0\b\0 _+{}|~:\"~<>?";
static const char KEYPAD[]  = "/*-+\n1234567890.";

static bool contains(const uint8_t* keys, uint8_t n, uint8_t k) {
  return memchr(keys, k, n) != nullptr;
}

void HidKeyboardSource::onReport(const uint8_t* data, uint16_t len) {
  if (len != 7 && len != 8) return;
  Report r;
  r.mods = data[0];
  memcpy(r.keys, data + len - KEYS, KEYS);
  if (r.keys[0] == KEY_ROLLOVER) return;   // too many keys down to tell which

  const uint8_t head = _head.load(std::memory_order_relaxed);
  if ((uint8_t)(head - _tail.load(std::memory_order_acquire)) >= QUEUE) {
    _forget.store(true);                   // the lost report may have been a release
    return;
  }
  _queue[head % QUEUE] = r;
  _head.store((uint8_t)(head + 1), std::memory_order_release);
}

InputEvent HidKeyboardSource::eventFor(uint8_t usage) {
  switch (usage) {
    case KEY_UP:       return InputEvent::NavUp;
    case KEY_DOWN:     return InputEvent::NavDown;
    case KEY_LEFT:     return InputEvent::NavLeft;
    case KEY_RIGHT:    return InputEvent::NavRight;
    case KEY_ESC:      return InputEvent::Back;
    case KEY_ENTER:
    case KEYPAD_ENTER: return InputEvent::Select;
    default:           return InputEvent::None;
  }
}

bool HidKeyboardSource::decode(uint8_t usage, InputReport& out) const {
  const bool shift = (_now.mods & MOD_SHIFT) != 0;
  out = InputReport();
  out.event = eventFor(usage);
  char ch = 0;
  if (usage >= KEY_A && usage <= KEY_Z)
    ch = (char)((shift != _caps ? 'A' : 'a') + (usage - KEY_A));
  else if (usage >= KEY_SYMBOLS && usage < KEY_SYMBOLS + sizeof(PLAIN) - 1)
    ch = (shift ? SHIFTED : PLAIN)[usage - KEY_SYMBOLS];
  else if (usage >= KEYPAD_FIRST && usage <= KEYPAD_LAST)
    ch = KEYPAD[usage - KEYPAD_FIRST];
  if ((_now.mods & ~MOD_SHIFT) == 0) out.ch = ch;   // Ctrl+C is not a 'c'
  return out.ch != 0 || out.event != InputEvent::None;
}

void HidKeyboardSource::take(const Report& r) {
  _freshCount = 0;
  for (uint8_t k : r.keys) {
    if (k == 0 || contains(_now.keys, KEYS, k) || contains(_fresh, _freshCount, k)) continue;
    if (k == KEY_CAPS) _caps = !_caps;
    else _fresh[_freshCount++] = k;
  }
  if (_repeatKey != 0 && !contains(r.keys, KEYS, _repeatKey)) _repeatKey = 0;
  _now = r;
}

bool HidKeyboardSource::poll(InputReport& out) {
  for (;;) {
    while (_freshCount > 0) {
      const uint8_t k = _fresh[0];
      memmove(_fresh, _fresh + 1, --_freshCount);
      if (!decode(k, out)) continue;
      _repeatKey = k;
      _nextRepeat = _clock() + REPEAT_DELAY_MS;
      return true;
    }
    const uint8_t tail = _tail.load(std::memory_order_relaxed);
    if (tail == _head.load(std::memory_order_acquire)) break;
    const Report r = _queue[tail % QUEUE];
    _tail.store((uint8_t)(tail + 1), std::memory_order_release);
    take(r);
  }
  if (_forget.exchange(false)) {
    _now = Report();
    _repeatKey = 0;
  }

  if (_repeatKey == 0 || (int32_t)(_clock() - _nextRepeat) < 0) return false;
  if (!decode(_repeatKey, out)) return false;
  const bool repeats = out.event != InputEvent::None ? (_repeatMask & maskBit(out.event)) != 0
                                                     : out.ch != 0;
  if (!repeats) return false;
  _nextRepeat = _clock() + REPEAT_INTERVAL_MS;
  out.repeat = true;
  return true;
}

uint16_t HidKeyboardSource::heldMask() const {
  uint16_t m = 0;
  for (uint8_t k : _now.keys) {
    const InputEvent e = eventFor(k);
    if (e != InputEvent::None) m |= maskBit(e);
  }
  return m;
}

}  // namespace mishmesh
