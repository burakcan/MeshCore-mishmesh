#pragma once

#include <stdint.h>

namespace mishmesh {
namespace pull {

// Which screen edge a sheet hangs from. A Top sheet opens by dragging down,
// a Bottom sheet by dragging up.
enum class Edge : uint8_t { Top, Bottom };

// Pixels of travel before a press is a pull rather than a tap.
constexpr int32_t DRAG_START = 8;
// Per input sample (roughly 500 px/s) that counts as a flick.
constexpr int32_t FLICK = 8;

// dy is the finger's travel since the press began, positive meaning down.
inline bool startsPull(Edge e, bool open, int32_t dy) {
  bool towardOpen = (e == Edge::Top) ? dy > DRAG_START : dy < -DRAG_START;
  bool towardShut = (e == Edge::Top) ? dy < -DRAG_START : dy > DRAG_START;
  return open ? towardShut : towardOpen;
}

// offset is how far the sheet is out: 0 when shut, height when open.
inline int32_t follow(Edge e, int32_t startOffset, int32_t dy, int32_t height) {
  int32_t next = (e == Edge::Top) ? startOffset + dy : startOffset - dy;
  if (next < 0) return 0;
  if (next > height) return height;
  return next;
}

// A flick decides the direction on its own; only a slow release falls back to
// whether the sheet is past halfway.
inline bool settlesOpen(Edge e, int32_t offset, int32_t height, int32_t vy) {
  if (e == Edge::Top) {
    if (vy > FLICK) return true;
    if (vy < -FLICK) return false;
  } else {
    if (vy < -FLICK) return true;
    if (vy > FLICK) return false;
  }
  return offset > height / 2;
}

inline uint8_t scrimOpa(int32_t offset, int32_t height, uint8_t maxOpa) {
  if (height <= 0) return 0;
  if (offset < 0) offset = 0;
  if (offset > height) offset = height;
  return (uint8_t)((int32_t)maxOpa * offset / height);
}

// Only one sheet may own a press at a time. A second sheet's claim fails until
// the owner releases, and releasing as a non-owner does nothing. A new press
// clears it, whoever held the last one: a press can end without its owner
// hearing of it (the input is reset when the panel sleeps).
struct PressOwner {
  const void* owner = nullptr;

  bool claim(const void* s) {
    if (owner != nullptr && owner != s) return false;
    owner = s;
    return true;
  }

  void release(const void* s) {
    if (owner == s) owner = nullptr;
  }

  void clear() { owner = nullptr; }
};

}  // namespace pull
}  // namespace mishmesh
