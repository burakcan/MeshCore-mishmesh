#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The font the text fonts fall back to for emoji: Twemoji images, with the
// joiners, variation selectors and skin-tone modifiers that ride along with
// them drawn as nothing. Built on first use (LVGL's pool).
const lv_font_t* emojiFont();

}  // namespace touch
}  // namespace mishmesh

#endif
