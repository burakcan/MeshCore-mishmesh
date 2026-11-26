#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <stdint.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Generated color emoji (EmojiData.cpp, from build_emoji.py): EMOJI_SIZE
// square RGB565A8 images, indexed alongside their codepoints in ascending
// order, and the picker's list in Unicode's order.
static const int EMOJI_GROUPS = 8;
extern const int EMOJI_SIZE;
extern const int EMOJI_COUNT;
extern const uint32_t EMOJI_CODEPOINT[];
extern const lv_image_dsc_t EMOJI_IMAGE[];
extern const int EMOJI_PICK_COUNT;
extern const char* const EMOJI_PICK[];
extern const uint16_t EMOJI_GROUP_START[EMOJI_GROUPS];

}  // namespace touch
}  // namespace mishmesh

#endif
