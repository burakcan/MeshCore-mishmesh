#pragma once

#include <mishmesh/core/InputSource.h>

namespace mishmesh {

// True while a source's events should reach the UI.
typedef bool (*GateFn)(void* ctx);

// Wraps a source whose presses must not wake the panel (a button that is easy
// to hit in a pocket). The inner source is still drained while the gate is
// closed, so a press made in the dark is consumed rather than replayed later.
class GatedSource : public InputSource {
  InputSource* _inner;
  GateFn _gate;
  void* _ctx;
public:
  GatedSource(InputSource* inner, GateFn gate, void* ctx)
      : _inner(inner), _gate(gate), _ctx(ctx) {}
  bool poll(InputReport& out) override {
    while (_inner->poll(out)) {
      if (!_gate || _gate(_ctx)) return true;
    }
    return false;
  }
  void setRepeatMask(uint16_t mask) override { _inner->setRepeatMask(mask); }
  void setRotation(int quarters) override { _inner->setRotation(quarters); }
  uint16_t heldMask() const override {
    return (!_gate || _gate(_ctx)) ? _inner->heldMask() : 0;
  }
};

}  // namespace mishmesh
