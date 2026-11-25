#pragma once

#include <stdint.h>

namespace mishmesh {

// LiPo voltage -> 0..100%, clamped (coarse linear curve).
inline int batteryPercent(uint16_t millivolts) {
  const int empty = 3300, full = 4200;
  if (millivolts <= empty) return 0;
  if (millivolts >= full) return 100;
  return (millivolts - empty) * 100 / (full - empty);
}

}  // namespace mishmesh
