#include <mishmesh/core/TouchGesture.h>

namespace mishmesh {

static int absi(int v) { return v < 0 ? -v : v; }

TouchGestureSource::TouchGestureSource(TouchReadFn read, void* ctx, MillisFn now,
                                       TouchTransform t, int tapSlopPx, int swipeMinPx)
    : _read(read), _ctx(ctx), _now(now), _t(t), _tapSlop(tapSlopPx), _swipeMin(swipeMinPx),
      _suspended(false), _down(false),
      _ignore(false), _sampled(false), _everSampled(false), _lastSample(0),
      _gate(nullptr), _gateCtx(nullptr), _x0(0), _y0(0), _dx(0), _dy(0), _t0(0),
      _pending(InputEvent::None) {}

void TouchGestureSource::setSuspended(bool s) {
  if (s == _suspended) return;
  _suspended = s;
  if (_down) _ignore = true;
  // Nothing is sampled while suspended, so a finger may have landed unseen:
  // assume one is down and let the first lifted sample clear it.
  if (!s) { _down = true; _ignore = true; }
}

void TouchGestureSource::feed(bool touched, int x, int y, uint32_t nowMs) {
  if (!touched) {
    if (_down && !_ignore && !_suspended) _pending = classifyRelease();
    _down = false;
    _ignore = false;
    return;
  }
  if (!_down) {
    _down = true;
    _ignore = _suspended;
    _x0 = x; _y0 = y; _dx = 0; _dy = 0; _t0 = nowMs;
    return;
  }
  if (_ignore || _suspended) return;
  int dx = x - _x0, dy = y - _y0;
  if (_t.swapXY) { int tmp = dx; dx = dy; dy = tmp; }
  if (_t.mirrorX) dx = -dx;
  if (_t.mirrorY) dy = -dy;
  // Slop is judged on the furthest excursion, not the end point: a finger that
  // wandered off and came back was not holding still.
  if (absi(dx) > absi(_dx)) _dx = dx;
  if (absi(dy) > absi(_dy)) _dy = dy;
  if (absi(_dx) <= _tapSlop && absi(_dy) <= _tapSlop &&
      nowMs - _t0 >= LONG_PRESS_MS) {
    _pending = InputEvent::SelectLong;
    _ignore = true;
  }
}

InputEvent TouchGestureSource::classifyRelease() const {
  const int ax = absi(_dx), ay = absi(_dy);
  if (ax <= _tapSlop && ay <= _tapSlop) return InputEvent::Select;
  if (ax >= ay) {
    if (ax < _swipeMin) return InputEvent::None;
    return _dx < 0 ? InputEvent::NavRight : InputEvent::NavLeft;
  }
  if (ay < _swipeMin) return InputEvent::None;
  return _dy < 0 ? InputEvent::NavDown : InputEvent::NavUp;
}

bool TouchGestureSource::poll(InputReport& out) {
  if (_pending == InputEvent::None) {
    if (_sampled) { _sampled = false; return false; }
    if (_gate) setSuspended(!_gate(_gateCtx));
    if (_suspended) return false;
    uint32_t now = _now ? _now() : 0;
    if (_everSampled && now - _lastSample < MIN_SAMPLE_MS) return false;
    _everSampled = true;
    _lastSample = now;
    int x = 0, y = 0;
    bool touched = _read ? _read(_ctx, x, y) : false;
    feed(touched, x, y, now);
    _sampled = true;
    if (_pending == InputEvent::None) { _sampled = false; return false; }
  }
  out.event = _pending;
  out.ch = 0;
  out.repeat = false;
  _pending = InputEvent::None;
  return true;
}

}  // namespace mishmesh
