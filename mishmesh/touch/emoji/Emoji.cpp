#ifdef MISHMESH_TOUCH_UI

#include "Emoji.h"
#include "EmojiData.h"

namespace mishmesh {
namespace touch {

// Sits the image on the text line: a little below the text's top, ending
// near its descender.
static const int32_t OFFSET_Y = -3;

static const void* imageFor(const lv_font_t* font, uint32_t unicode, uint32_t next, int32_t* offsetY,
                            void* user) {
  (void)font;
  (void)next;
  (void)user;
  int lo = 0, hi = EMOJI_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (EMOJI_CODEPOINT[mid] == unicode) {
      *offsetY = OFFSET_Y;
      return &EMOJI_IMAGE[mid];
    }
    if (EMOJI_CODEPOINT[mid] < unicode) lo = mid + 1;
    else hi = mid - 1;
  }
  return nullptr;
}

// Parts of an emoji sequence with no picture of their own: skin tones and
// joined sequences (families, professions) show their base emoji. Country
// flags (two regional letters) have no images and show as boxes.
static bool zeroWidth(uint32_t c) {
  return c == 0x200D || c == 0xFE0E || c == 0xFE0F || c == 0x20E3 || (c >= 0x1F3FB && c <= 0x1F3FF) ||
         (c >= 0xE0020 && c <= 0xE007F);
}

static bool marksGlyph(const lv_font_t* font, lv_font_glyph_dsc_t* dsc, uint32_t unicode, uint32_t next) {
  (void)font;
  (void)next;
  if (!zeroWidth(unicode)) return false;
  dsc->adv_w = 0;
  dsc->box_w = 0;
  dsc->box_h = 0;
  dsc->ofs_x = 0;
  dsc->ofs_y = 0;
  dsc->format = LV_FONT_GLYPH_FORMAT_A1;
  dsc->is_placeholder = 0;
  return true;
}

static const void* marksBitmap(lv_font_glyph_dsc_t* dsc, lv_draw_buf_t* buf) {
  (void)dsc;
  (void)buf;
  return nullptr;
}

const lv_font_t* emojiFont() {
  static lv_font_t marks;
  static bool ready = false;
  if (!ready) {
    lv_font_t* images = lv_imgfont_create(EMOJI_SIZE, imageFor, nullptr);
    marks.get_glyph_dsc = marksGlyph;
    marks.get_glyph_bitmap = marksBitmap;
    marks.line_height = EMOJI_SIZE;
    marks.fallback = images;
    ready = true;
  }
  return &marks;
}

}  // namespace touch
}  // namespace mishmesh

#endif
