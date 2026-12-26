#pragma once

#include <mishmesh/core/InputEvent.h>

namespace mishmesh {

// Turns press/release edges of a 3x4 phone keypad into reports. A tap reports on
// release and a hold reports once while the key is still down, so the two can
// mean different things. One key at a time: a second press replaces the first.
class PadKeyDecoder {
public:
  static const uint32_t HOLD_MS = 800;

  // key: '0'-'9', '*' or '#'. Returns true when `out` holds a report.
  bool onKey(char key, bool down, uint32_t nowMs, InputReport& out) {
    if (down) {
      _key = key;
      _since = nowMs;
      return false;
    }
    if (key != _key) return false;   // replaced by a later press, or already reported as held
    _key = 0;
    fill(key, false, out);
    return true;
  }

  bool tick(uint32_t nowMs, InputReport& out) {
    if (_key == 0 || nowMs - _since < HOLD_MS) return false;
    fill(_key, true, out);
    _key = 0;
    return true;
  }

private:
  char _key = 0;
  uint32_t _since = 0;

  static void fill(char key, bool held, InputReport& out) {
    out = InputReport();
    out.ch = key;
    out.pad = true;
    out.held = held;
    switch (key) {
      case '2': out.event = InputEvent::NavUp; break;
      case '8': out.event = InputEvent::NavDown; break;
      case '4': out.event = InputEvent::NavLeft; break;
      case '6': out.event = InputEvent::NavRight; break;
      case '5': out.event = held ? InputEvent::SelectLong : InputEvent::Select; break;
      case '*': out.event = InputEvent::Back; break;
      default: break;
    }
  }
};

}  // namespace mishmesh
