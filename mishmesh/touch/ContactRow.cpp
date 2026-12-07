#ifdef MISHMESH_TOUCH_UI

#include "ContactRow.h"
#include "Ui.h"
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const int AVATAR = 30;

// Children of a row, in the order contactRow() creates them.
enum { ROW_AVATAR, ROW_TEXT, ROW_META };
enum { TEXT_NAME, TEXT_DETAIL };
enum { META_STAR, META_NOTE };

Icon contactIcon(uint8_t type) {
  switch (type) {
    case (uint8_t)ContactKind::Repeater: return Icon::Repeater;
    case (uint8_t)ContactKind::Room: return Icon::Chat;
    case (uint8_t)ContactKind::Sensor: return Icon::Cpu;
    default: return Icon::User;
  }
}

void setContactAvatar(lv_obj_t* a, const ContactView& v) {
  char text[12] = "";
  if (v.type == (uint8_t)ContactKind::Chat) nameInitials(v.name, text, sizeof(text));
  if (text[0] != '\0') setAvatarText(a, text);
  else setAvatarIcon(a, contactIcon(v.type));
}

lv_obj_t* contactRow(lv_obj_t* parent) {
  lv_obj_t* row = listRow(parent);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  avatar(row, AVATAR);

  lv_obj_t* text = box(row);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  oneLine(label(text, Type::Body, Token::Text, ""));
  oneLine(label(text, Type::Caption, Token::TextDim, ""));

  lv_obj_t* meta = box(row);
  lv_obj_set_size(meta, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(meta, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(meta, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  label(meta, Type::Body, Token::Text, STAR_ON);
  label(meta, Type::Caption, Token::TextDim, "");
  return row;
}

void fillContactRow(lv_obj_t* row, const ContactView& v, const char* detail, const char* note, bool star) {
  setContactAvatar(lv_obj_get_child(row, ROW_AVATAR), v);
  lv_obj_t* text = lv_obj_get_child(row, ROW_TEXT);
  setText(lv_obj_get_child(text, TEXT_NAME), v.name);
  setText(lv_obj_get_child(text, TEXT_DETAIL), detail);
  lv_obj_t* meta = lv_obj_get_child(row, ROW_META);
  lv_obj_t* s = lv_obj_get_child(meta, META_STAR);
  if (star) lv_obj_remove_flag(s, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(s, LV_OBJ_FLAG_HIDDEN);
  setText(lv_obj_get_child(meta, META_NOTE), note);
}

}  // namespace touch
}  // namespace mishmesh

#endif
