#ifdef MISHMESH_TOUCH_UI

#include "Glance.h"
#include "State.h"
#include "Ui.h"
#include "Wallpaper.h"

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

void glanceClock(lv_obj_t* parent, int marginTop) {
  lv_obj_t* clock = label(parent, Type::Display, wallInk(Token::Text), "");
  // Digits have no descenders: drop the space the font keeps below them.
  const lv_font_t* font = theme::font(Type::Display);
  lv_obj_set_height(clock, lv_font_get_line_height(font) - font->base_line);
  lv_obj_set_style_margin_top(clock, marginTop, 0);
  lv_label_bind_text(clock, state::clock(), nullptr);
  lv_label_bind_text(label(parent, Type::Small, wallInk(Token::TextDim), ""), state::date(), nullptr);
}

static void unreadChanged(lv_observer_t* o, lv_subject_t* s) {
  fadeShow(lv_observer_get_target_obj(o), lv_subject_get_int(s) > 0);
}

void glanceUnread(lv_obj_t* card, int marginTop, int padVer) {
  if (wallpaper().has()) setGlass(card);
  lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_margin_top(card, marginTop, 0);
  lv_obj_set_style_pad_hor(card, theme::space(4), 0);
  lv_obj_set_style_pad_ver(card, padVer, 0);
  lv_obj_set_style_pad_row(card, theme::space(0), 0);
  lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
  lv_label_bind_text(label(card, Type::BodyStrong, wallInk(Token::Text), ""), state::unreadTitle(), nullptr);
  lv_obj_t* preview = label(card, Type::Small, wallInk(Token::TextDim), "");
  oneLine(preview);
  lv_label_bind_text(preview, state::unreadPreview(), nullptr);
  // The observer runs at once, and would fade an empty card out.
  if (lv_subject_get_int(state::unreadCount()) == 0) lv_obj_add_flag(card, LV_OBJ_FLAG_HIDDEN);
  lv_subject_add_observer_obj(state::unreadCount(), unreadChanged, card, nullptr);
}

}  // namespace touch
}  // namespace mishmesh

#endif
