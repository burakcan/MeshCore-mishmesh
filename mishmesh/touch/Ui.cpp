#ifdef MISHMESH_TOUCH_UI

#include "Ui.h"
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

lv_obj_t* newScreen() {
  lv_obj_t* scr = lv_obj_create(nullptr);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(scr, theme::style(Style::Screen), 0);
  return scr;
}

lv_obj_t* box(lv_obj_t* parent) {
  lv_obj_t* b = lv_obj_create(parent);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  return b;
}

lv_obj_t* label(lv_obj_t* parent, Type type, Token color, const char* text) {
  lv_obj_t* l = lv_label_create(parent);
  if (type != Type::Body) lv_obj_add_style(l, theme::textStyle(type), 0);
  if (color != Token::Text) lv_obj_add_style(l, theme::colorStyle(color), 0);
  lv_label_set_text(l, text);
  return l;
}

lv_obj_t* iconLabel(lv_obj_t* parent, theme::Icon icon, int px, Token color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_add_style(l, theme::iconStyle(px), 0);
  if (color != Token::Text) lv_obj_add_style(l, theme::colorStyle(color), 0);
  lv_label_set_text(l, theme::icon(icon));
  return l;
}

void setText(lv_obj_t* l, const char* text) {
  if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}

void setType(lv_obj_t* l, Type type) {
  if (lv_obj_get_style_text_font(l, LV_PART_MAIN) == theme::font(type)) return;
  for (int t = 0; t <= (int)Type::Badge; t++) lv_obj_remove_style(l, theme::textStyle((Type)t), 0);
  lv_obj_add_style(l, theme::textStyle(type), 0);
}

void oneLine(lv_obj_t* l) {
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_width(l, LV_PCT(100));
  lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN)));
}

lv_obj_t* card(lv_obj_t* parent) {
  lv_obj_t* c = box(parent);
  lv_obj_add_style(c, theme::style(Style::Card), 0);
  return c;
}

// A shown-but-unavailable button stays in place, disabled, until its feature
// exists.
static lv_obj_t* newButton(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  if (onClick != nullptr) lv_obj_add_event_cb(b, onClick, LV_EVENT_CLICKED, ctx);
  else lv_obj_add_state(b, LV_STATE_DISABLED);
  return b;
}

lv_obj_t* tappableCard(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* c = newButton(parent, onClick, ctx);
  lv_obj_add_style(c, theme::style(Style::Card), 0);
  return c;
}

lv_obj_t* button(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx) {
  return newButton(parent, onClick, ctx);
}

lv_obj_t* accentButton(lv_obj_t* parent, const char* text, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* b = newButton(parent, onClick, ctx);
  lv_obj_add_style(b, theme::style(Style::AccentButton), 0);
  lv_obj_center(label(b, Type::BodyStrong, Token::OnAccent, text));
  return b;
}

// A button that is not drawn as one: rows and the header's back control.
static lv_obj_t* bareButton(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* b = newButton(parent, onClick, ctx);
  lv_obj_remove_style(b, theme::style(Style::Button), 0);
  lv_obj_remove_style(b, theme::style(Style::PressedOnSurface), LV_STATE_PRESSED);
  lv_obj_add_style(b, theme::style(Style::PressedOnBg), LV_STATE_PRESSED);
  return b;
}

lv_obj_t* listRow(lv_obj_t* parent) {
  lv_obj_t* r = bareButton(parent, nullptr, nullptr);
  lv_obj_remove_state(r, LV_STATE_DISABLED);
  lv_obj_add_style(r, theme::style(Style::ListRow), 0);
  return r;
}

lv_obj_t* avatar(lv_obj_t* parent, int size) {
  lv_obj_t* a = box(parent);
  lv_obj_add_style(a, theme::style(Style::Avatar), 0);
  lv_obj_set_size(a, size, size);
  lv_obj_center(label(a, Type::BodyStrong, Token::TextDim, ""));
  return a;
}

lv_obj_t* badge(lv_obj_t* parent, int height) {
  lv_obj_t* b = box(parent);
  lv_obj_add_style(b, theme::style(Style::Pill), 0);
  lv_obj_set_size(b, LV_SIZE_CONTENT, height);
  lv_obj_set_style_min_width(b, height, 0);
  lv_obj_center(label(b, Type::Badge, Token::OnAccent, ""));
  return b;
}

lv_obj_t* header(lv_obj_t* scr, const char* title, lv_event_cb_t onBack, void* ctx) {
  lv_obj_t* h = box(scr);
  lv_obj_set_size(h, LV_PCT(100), theme::HEADER_H);
  lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(h, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(h, theme::space(1), 0);
  // The chevron alone is too small to hit; the button spans the header height.
  lv_obj_t* back = bareButton(h, onBack, ctx);
  lv_obj_set_size(back, theme::HEADER_H, theme::HEADER_H);
  lv_obj_center(iconLabel(back, theme::Icon::Back, 18, Token::Text));
  lv_obj_t* t = label(h, Type::Title, Token::Text, title);
  lv_obj_set_flex_grow(t, 1);
  lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(t, lv_font_get_line_height(theme::font(Type::Title)));
  return h;
}

lv_obj_t* scrim() {
  lv_obj_t* s = box(lv_layer_top());
  lv_obj_set_size(s, LV_PCT(100), LV_PCT(100));
  lv_obj_add_style(s, theme::style(Style::Scrim), 0);
  lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
  return s;
}

}  // namespace touch
}  // namespace mishmesh

#endif
