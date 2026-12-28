#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <stdint.h>

namespace mishmesh {
namespace touch {

// The start-up picture, RGB565 high byte first as the panel takes it, already
// blended onto SPLASH_BG.
extern const int SPLASH_W, SPLASH_H;
extern const uint8_t SPLASH_BG[2];
extern const uint8_t SPLASH_PIXELS[];

}  // namespace touch
}  // namespace mishmesh

#endif
