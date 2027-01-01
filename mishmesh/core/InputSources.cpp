#include <mishmesh/core/InputSources.h>

namespace mishmesh {

static Gesture toGesture(int buttonEvent) {
  switch (buttonEvent) {
    case BUTTON_EVENT_CLICK:        return Gesture::Click;
    case BUTTON_EVENT_LONG_PRESS:   return Gesture::LongPress;
    case BUTTON_EVENT_DOUBLE_CLICK: return Gesture::DoubleClick;
    case BUTTON_EVENT_TRIPLE_CLICK: return Gesture::TripleClick;
    default:                        return Gesture::None;
  }
}

bool RotarySource::poll(InputReport& out) {
  if (!_rotary) return false;
  RotaryInputEvent ev = _rotary->poll();
  if (ev == RotaryInputEvent::None) return false;
  out.event = ev == RotaryInputEvent::Next ? InputEvent::NavDown : InputEvent::NavUp;
  out.ch = 0;
  out.repeat = false;
  return true;
}

bool ExistingButtonGestureSource::poll(InputReport& out) {
  if (!_btn) return false;
  InputEvent ev = mapGesture(_map, toGesture(_btn->check()));
  if (ev == InputEvent::None) return false;
  out.event = ev;
  out.ch = 0;
  out.repeat = false;
  return true;
}

bool ButtonGestureSource::poll(InputReport& out) {
  // Level-driven and edge-triggered: the click fires once on the press edge, then
  // (when its click event is in the repeat mask) auto-repeats while held. A press
  // carried over a foreground change is swallowed until released (_suppress).
  uint32_t now = millis();
  bool raw = _btn.isPressed();
  if (raw != _rawPressed) { _rawPressed = raw; _rawSince = now; }
  bool pressed = _wasPressed;
  if ((uint32_t)(now - _rawSince) >= DEBOUNCE_MS) pressed = _rawPressed;

  if (!pressed) {                                  // released: re-arm
    _wasPressed = false;
    _suppress = false;
    return false;
  }
  if (_map.click == InputEvent::None) { _wasPressed = true; return false; }

  if (!_wasPressed) {                              // press edge
    _wasPressed = true;
    _nextRepeat = now + REPEAT_DELAY_MS;
    if (_suppress) return false;                   // held across a context change: ignore
    out.event = _map.click; out.ch = 0; out.repeat = false;
    return true;
  }
  if (_suppress) return false;
  if ((_repeatMask & maskBit(_map.click)) &&
      (int32_t)(now - _nextRepeat) >= 0) {   // held: repeat
    _nextRepeat = now + REPEAT_INTERVAL_MS;
    out.event = _map.click; out.ch = 0; out.repeat = true;
    return true;
  }
  return false;
}

bool DirectionalSource::poll(InputReport& out) {
  // The center press uses the gesture FSM so a hold can be distinguished from a
  // tap (click -> Select, long-press -> SelectLong). check() must run every poll
  // to advance that FSM; the 4 directions stay level-driven for snappy repeats.
  Gesture pg = toGesture(_press.check());

  struct Item { MomentaryButton* btn; Direction dir; };
  Item items[] = {
    {&_up, Direction::Up},
    {&_down, Direction::Down},
    {&_left, Direction::Left},
    {&_right, Direction::Right},
  };
  uint32_t now = millis();
  for (int i = 0; i < 4; i++) {
    Item& it = items[i];
    // Debounce: accept a level change only after it has held steady, so contact
    // bounce on press/release can't fire a spurious second step.
    bool raw = it.btn->isPressed();
    if (raw != _rawPressed[i]) { _rawPressed[i] = raw; _rawSince[i] = now; }
    bool pressed = _wasPressed[i];
    if ((uint32_t)(now - _rawSince[i]) >= DEBOUNCE_MS) pressed = _rawPressed[i];

    // Repeat follows what the press MEANS, not which pin it came from: with the
    // map or a rotation in play, the physical up/down keys are not necessarily
    // the ones that scroll a list.
    InputEvent ev = rotateDirection(mapDirection(_map, it.dir), _rotation);
    if (pressed && !_wasPressed[i]) {              // press edge: fire immediately, arm repeat
      _wasPressed[i] = true;
      _nextRepeat[i] = now + REPEAT_DELAY_MS;
      if (ev != InputEvent::None) { out.event = ev; out.ch = 0; return true; }
    } else if (pressed) {                          // held: repeat if ev is in the repeat mask
      bool repeats = ev != InputEvent::None && (_repeatMask & maskBit(ev)) != 0;
      if (repeats && (int32_t)(now - _nextRepeat[i]) >= 0) {
        _nextRepeat[i] = now + REPEAT_INTERVAL_MS;
        if (ev != InputEvent::None) { out.event = ev; out.ch = 0; return true; }
      }
    } else {
      _wasPressed[i] = false;                      // released
    }
  }
  if (pg == Gesture::Click && _map.press != InputEvent::None) {
    out.event = _map.press; out.ch = 0; return true;
  }
  if (pg == Gesture::LongPress && _map.pressLong != InputEvent::None) {
    out.event = _map.pressLong; out.ch = 0; return true;
  }
  return false;
}

uint16_t ButtonGestureSource::heldMask() const {
  // Report held only when debounced-down and not suppressed (a press carried
  // across a foreground change is ignored until released). Click maps to Back.
  if (!_wasPressed || _suppress || _map.click == InputEvent::None) return 0;
  return maskBit(_map.click);
}

uint16_t DirectionalSource::heldMask() const {
  // The 4 directions carry debounced live state in _wasPressed[0..3]
  // (up,down,left,right). Center (Select) stays discrete - not reported here.
  static const Direction dirs[4] = {
    Direction::Up, Direction::Down, Direction::Left, Direction::Right
  };
  uint16_t mask = 0;
  for (int i = 0; i < 4; i++) {
    if (!_wasPressed[i]) continue;
    InputEvent ev = rotateDirection(mapDirection(_map, dirs[i]), _rotation);
    if (ev != InputEvent::None) mask |= maskBit(ev);
  }
  return mask;
}

}  // namespace mishmesh
