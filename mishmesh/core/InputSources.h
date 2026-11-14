#pragma once

#include <helpers/ui/MomentaryButton.h>
#include <mishmesh/core/InputSource.h>
#include <mishmesh/core/InputMapping.h>
#ifdef KEYBOARD
#include <BLEKeyboard.h>
#endif

namespace mishmesh {

// One button mapped to its GestureMap.click event. Edge-triggered: fires once on
// the press edge (immediate, no release latency), and - when its click event is
// in the foreground applet's repeat mask - auto-repeats while held (delay, then
// steady interval; the mask decides, so a click mapped to NavDown repeats under
// the same rule a joystick direction would). `reverse`/`pulldownup` describe the
// wiring (active-low pull-up boards pass reverse=true). The GestureMap's
// long/double/triple fields are inert: mishmesh needs 2-axis nav, so a single
// button can't drive the UI, and a hold means "repeat", not a distinct gesture.
// A button still held across a foreground change is ignored until released, so
// its hold can't leak into the newly revealed screen.
class ButtonGestureSource : public InputSource {
  static const uint32_t REPEAT_DELAY_MS = 350;     // hold this long before repeats start
  static const uint32_t REPEAT_INTERVAL_MS = 90;   // then one repeat per this many ms
  static const uint32_t DEBOUNCE_MS = 25;          // a level must be stable this long to count
  MomentaryButton _btn;
  GestureMap _map;
  uint16_t _repeatMask;  // host-set: which events repeat while held
  bool _wasPressed;      // debounced press state
  bool _rawPressed;      // last raw read
  bool _suppress;        // ignore the in-progress hold until released (set on context change)
  uint32_t _rawSince;    // when the raw read last changed
  uint32_t _nextRepeat;  // next repeat deadline while held
public:
  ButtonGestureSource(int8_t pin, const GestureMap& map, int long_press_ms = 1000,
                      bool reverse = false, bool pulldownup = false)
      : _btn(pin, long_press_ms, reverse, pulldownup, /*multiclick*/false), _map(map),
        _repeatMask(0), _wasPressed(false), _rawPressed(false), _suppress(false),
        _rawSince(0), _nextRepeat(0) {}
  void begin() { _btn.begin(); }
  // Called by the host on every foreground change with the new applet's preference.
  // If the button is held at that moment, swallow the rest of this press so it
  // can't act on the revealed screen.
  void setRepeatMask(uint16_t mask) override {
    _repeatMask = mask;
    if (_wasPressed) _suppress = true;
  }
  bool poll(InputReport& out) override;
  uint16_t heldMask() const override;
};

// A 5-way joystick / D-pad. Each direction fires on the press edge; holding a
// direction whose (mapped, rotated) event is in the repeat mask auto-repeats
// (fast scroll). Debounce is this source's own job (DEBOUNCE_MS level filter
// below), so the buttons here are read directly (isPressed), not via gestures.
class DirectionalSource : public InputSource {
  static const uint32_t REPEAT_DELAY_MS = 350;     // hold this long before repeats start
  static const uint32_t REPEAT_INTERVAL_MS = 90;   // then one step per this many ms
  static const uint32_t DEBOUNCE_MS = 25;          // a level must be stable this long to count
  MomentaryButton _up, _down, _left, _right, _press;
  DirectionalMap _map;
  bool     _wasPressed[5];   // up,down,left,right,press (debounced)
  uint32_t _nextRepeat[5];
  bool     _rawPressed[5];   // last raw read, for debouncing
  uint32_t _rawSince[5];     // when the raw read last changed
  int      _rotation = 0;    // quarter turns, see InputSource::setRotation
  uint16_t _repeatMask = 0;  // host-set, see InputSource::setRepeatMask
public:
  DirectionalSource(int8_t up, int8_t down, int8_t left, int8_t right, int8_t press,
                    const DirectionalMap& map = DirectionalMap(), int long_press_ms = 1000,
                    bool reverse = false, bool pulldownup = false)
      : _up(up, long_press_ms, reverse, pulldownup, /*multiclick*/false),
        _down(down, long_press_ms, reverse, pulldownup, /*multiclick*/false),
        _left(left, long_press_ms, reverse, pulldownup, /*multiclick*/false),
        _right(right, long_press_ms, reverse, pulldownup, /*multiclick*/false),
        _press(press, long_press_ms, reverse, pulldownup, /*multiclick*/false), _map(map) {
    for (int i = 0; i < 5; i++) { _wasPressed[i] = false; _nextRepeat[i] = 0; _rawPressed[i] = false; _rawSince[i] = 0; }
  }
  void begin() {
    _up.begin(); _down.begin(); _left.begin(); _right.begin(); _press.begin();
  }
  bool poll(InputReport& out) override;
  uint16_t heldMask() const override;
  // Mounted hardware: the stick turns with the screen. See InputSource::setRotation.
  void setRotation(int quarters) override { _rotation = ((quarters % 4) + 4) % 4; }
  void setRepeatMask(uint16_t mask) override { _repeatMask = mask; }
};

#ifdef KEYBOARD
class KeyboardSource : public InputSource {

  public:
    KeyboardSource(BLEKeyboard *kb)
    {
      kbObject = kb;
    }
    void begin()
    {
        kbObject->begin();
    }
    bool poll(InputReport& out) override {
      KeyEvent k;
      if (kbObject->readEvent(k))
      {
        switch(k)
        {
          case KeyEvent::Up:
            out.event = InputEvent::NavUp;
            break;
          case KeyEvent::Down:
            out.event = InputEvent::NavDown;
            break;
          case KeyEvent::Left:
            out.event = InputEvent::NavLeft;
            break;
          case KeyEvent::Right:
            out.event = InputEvent::NavRight;
            break;
          case KeyEvent::Escape:
            out.event = InputEvent::Back;
            break;
          case KeyEvent::Enter:
            out.event = InputEvent::Select;
            break;
          default:
            out.event = InputEvent::None;
            return false;
        }
        return true;
      }
      return false;
    }

    void setRepeatMask(uint16_t mask) override { _repeatMask = mask; }

  private:
    BLEKeyboard *kbObject = nullptr;
    int      _rotation = 0;    // quarter turns, see InputSource::setRotation
    uint16_t _repeatMask = 0;  // host-set, see InputSource::setRepeatMask
};
#endif

// TCA8418 3x4 matrix keyboard. It is detected and configured by begin(); when
// present, poll() translates the Meshtastic T9 layout into text and navigation.
class TCA8418KeyboardSource : public InputSource {
public:
  enum : uint8_t { KEY_COUNT = 12, REPORT_QUEUE_SIZE = 4 };

private:
  InputReport _reports[REPORT_QUEUE_SIZE];
  uint8_t _reportHead = 0;
  uint8_t _reportCount = 0;
  uint8_t _activeKey = 0xFF;
  uint8_t _activeTapIndex = 0;
  uint32_t _pressedAt = 0;
  bool _replacePrevious = false;
  bool _hasLastTap = false;
  uint8_t _lastTapKey = 0xFF;
  uint8_t _lastTapIndex = 0;
  uint32_t _lastTapAt = 0;
  bool _detected = false;

  bool readRegister(uint8_t reg, uint8_t& value);
  bool writeRegister(uint8_t reg, uint8_t value);
  bool enqueue(InputEvent event, char ch = 0);
  bool dequeue(InputReport& out);
  void handleKeyEvent(uint8_t keyEvent, uint32_t now);

public:
  bool begin();
  bool detected() const { return _detected; }
  bool poll(InputReport& out) override;
};

}  // namespace mishmesh
