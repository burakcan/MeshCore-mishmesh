#pragma once

#include <stdint.h>
#include <mishmesh/core/InputSource.h>
#include <mishmesh/core/GatedSource.h>

namespace mishmesh {

// Applied to finger travel before classification, so a touch controller that
// is not aligned with the panel is corrected here rather than downstream.
// Swap runs before the mirrors.
struct TouchTransform {
  bool swapXY = false;
  bool mirrorX = false;
  bool mirrorY = false;
};

// Reads the panel: true while touched, coordinates in logical pixels.
typedef bool (*TouchReadFn)(void* ctx, int& x, int& y);
typedef uint32_t (*MillisFn)();

// A touch panel driven as a gesture pad until applets learn to take pointer
// input: one contact becomes at most one semantic event. Swipes follow the
// content-follows-finger convention, so pushing the finger up scrolls a list
// down (NavDown) and pushing it left reveals what is to the right (NavRight).
class TouchGestureSource : public InputSource {
public:
  static const int      TAP_SLOP_PX   = 6;     // travel still read as a tap
  static const int      SWIPE_MIN_PX  = 12;    // dominant-axis travel for a swipe
  static const uint32_t LONG_PRESS_MS = 600;
  // The controller shares its I2C port with other chips; there is nothing to
  // gain from reading it more often than a finger can move.
  static const uint32_t MIN_SAMPLE_MS = 10;

  TouchGestureSource(TouchReadFn read, void* ctx, MillisFn now,
                     TouchTransform t = TouchTransform(),
                     int tapSlopPx = TAP_SLOP_PX, int swipeMinPx = SWIPE_MIN_PX);

  void feed(bool touched, int x, int y, uint32_t nowMs);
  // While suspended (panel off) samples are dropped, and any contact that was
  // down at either edge is ignored until the finger lifts - a gesture that
  // straddles a wake must not arrive half-formed.
  void setSuspended(bool s);
  // Polled at every sample, so the source suspends the moment the panel goes
  // dark even if that happens partway through a host loop.
  void setGate(GateFn gate, void* ctx) { _gate = gate; _gateCtx = ctx; }
  // Takes one sample per host drain: the host polls until false, and a held
  // finger must not keep that loop spinning.
  bool poll(InputReport& out) override;

private:
  TouchReadFn _read;
  void* _ctx;
  MillisFn _now;
  TouchTransform _t;
  int _tapSlop, _swipeMin;
  bool _suspended;
  bool _down;          // contact in progress
  bool _ignore;        // current contact is void (suspension, long press spent)
  bool _sampled;       // this drain already took its sample
  bool _everSampled;
  uint32_t _lastSample;
  GateFn _gate;
  void* _gateCtx;
  int _x0, _y0, _dx, _dy;
  uint32_t _t0;
  InputEvent _pending;

  InputEvent classifyRelease() const;
};

}  // namespace mishmesh
