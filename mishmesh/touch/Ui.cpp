#ifdef MISHMESH_TOUCH_UI

#include "Ui.h"
#include "AppCatalog.h"
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

bool portrait() {
  return lv_display_get_vertical_resolution(nullptr) > lv_display_get_horizontal_resolution(nullptr);
}

bool turned(lv_event_t* e) {
  const lv_area_t* was = (const lv_area_t*)lv_event_get_param(e);
  if (was == nullptr) return false;
  lv_obj_t* obj = (lv_obj_t*)lv_event_get_target(e);
  bool tallNow = lv_obj_get_height(obj) > lv_obj_get_width(obj);
  return tallNow != (lv_area_get_height(was) > lv_area_get_width(was));
}

bool releasedOn(lv_event_t* e) {
  lv_indev_t* indev = lv_indev_active();
  if (indev == nullptr) return false;
  lv_point_t p;
  lv_indev_get_point(indev, &p);
  return lv_obj_hit_test((lv_obj_t*)lv_event_get_current_target(e), &p);
}

void slidOff(lv_event_t* e) {
  if (!releasedOn(e)) lv_obj_remove_state((lv_obj_t*)lv_event_get_current_target(e), LV_STATE_PRESSED);
}

lv_obj_t* newScreen() {
  lv_obj_t* scr = lv_obj_create(nullptr);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_style(scr, theme::style(Style::Screen), 0);
  lv_obj_set_style_pad_top(scr, theme::STATUS_BAR_H, 0);
  return scr;
}

lv_obj_t* box(lv_obj_t* parent) {
  lv_obj_t* b = lv_obj_create(parent);
  // Not clickable either: a tap goes to the deepest clickable object, so a
  // clickable box inside a button or list row would swallow the row's clicks.
  lv_obj_remove_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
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

lv_obj_t* iconTile(lv_obj_t* parent, int size, theme::Icon icon, int glyphPx) {
  lv_obj_t* t = box(parent);
  lv_obj_set_size(t, size, size);
  lv_obj_center(iconLabel(t, icon, glyphPx, Token::Text));
  return t;
}

lv_obj_t* appTile(lv_obj_t* parent, int app, theme::Style shape, int size, int glyphPx) {
  lv_obj_t* t = iconTile(parent, size, apps::icon((apps::App)app), glyphPx);
  lv_obj_add_flag(t, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_add_style(t, theme::style(shape), 0);
  lv_obj_add_style(t, theme::appColorStyle(app), 0);
  lv_obj_add_style(lv_obj_get_child(t, 0), theme::appInkStyle(app), 0);
  return t;
}

void setText(lv_obj_t* l, const char* text) {
  if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}

void setType(lv_obj_t* l, Type type) {
  if (lv_obj_get_style_text_font(l, LV_PART_MAIN) == theme::font(type)) return;
  for (int t = 0; t <= (int)Type::Badge; t++) lv_obj_remove_style(l, theme::textStyle((Type)t), 0);
  lv_obj_add_style(l, theme::textStyle(type), 0);
}

void setColor(lv_obj_t* l, Token color) {
  for (int t = 0; t <= (int)Token::OnDanger; t++) lv_obj_remove_style(l, theme::colorStyle((Token)t), 0);
  lv_obj_add_style(l, theme::colorStyle(color), 0);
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

lv_obj_t* pressable(lv_obj_t* parent) {
  lv_obj_t* b = lv_button_create(parent);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
  return b;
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
  lv_obj_add_style(h, theme::style(Style::BarTop), 0);
  // The fill runs up behind the global status bar so the two read as one
  // panel, the way a phone's app bar does. The screen's top pad still
  // reserves the status row; the negative margin only moves the fill.
  lv_obj_set_size(h, LV_PCT(100), theme::STATUS_BAR_H + theme::HEADER_H);
  lv_obj_set_style_margin_top(h, -theme::STATUS_BAR_H, 0);
  lv_obj_set_style_pad_top(h, theme::STATUS_BAR_H, 0);
  // Every screen's content starts this far below the bar; screens do not
  // pad their own tops for it.
  lv_obj_set_style_margin_bottom(h, theme::space(1), 0);
  lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(h, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(h, theme::space(1), 0);
  // The chevron alone is too small to hit; the button spans the header height.
  lv_obj_t* back = bareButton(h, onBack, ctx);
  lv_obj_set_size(back, theme::HEADER_H, theme::HEADER_H);
  lv_obj_set_ext_click_area(back, theme::space(1));
  lv_obj_center(iconLabel(back, theme::Icon::Back, 18, Token::Text));
  lv_obj_t* t = label(h, Type::Title, Token::Text, title);
  lv_obj_set_flex_grow(t, 1);
  lv_label_set_long_mode(t, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_set_height(t, lv_font_get_line_height(theme::font(Type::Title)));
  return h;
}

lv_obj_t* headerAction(lv_obj_t* h, theme::Icon icon, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* b = bareButton(h, onClick, ctx);
  lv_obj_set_size(b, theme::HEADER_H, theme::HEADER_H);
  lv_obj_center(iconLabel(b, icon, 18, Token::Text));
  return b;
}

lv_obj_t* settingsList(lv_obj_t* scr) {
  lv_obj_t* list = box(scr);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_bottom(list, theme::space(4), 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(list, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
  return list;
}

void groupGap(lv_obj_t* list) {
  lv_obj_t* g = box(list);
  lv_obj_set_size(g, LV_PCT(100), theme::space(5));
}

static lv_obj_t* rowBase(lv_obj_t* row, const char* text) {
  lv_obj_set_size(row, LV_PCT(100), theme::ROW_H);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* l = label(row, Type::Body, Token::Text, text);
  lv_obj_set_flex_grow(l, 1);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  return l;
}

lv_obj_t* settingsRow(lv_obj_t* list, const char* text, lv_event_cb_t onClick, void* ctx, bool drill, int lead) {
  lv_obj_t* row = listRow(list);
  if (onClick != nullptr) lv_obj_add_event_cb(row, onClick, LV_EVENT_CLICKED, ctx);
  if (lead >= 0) {
    lv_obj_set_style_pad_column(row, theme::space(3), 0);
    iconLabel(row, (theme::Icon)lead, 18, Token::TextDim);
  }
  rowBase(row, text);
  label(row, Type::Small, Token::TextDim, "");
  if (drill) iconLabel(row, theme::Icon::Forward, 16, Token::TextDim);
  return row;
}

lv_obj_t* rowValue(lv_obj_t* row) { return lv_obj_get_child(row, 1); }

// A tap anywhere on the row flips the switch, as if the switch was tapped.
static void switchRowClicked(lv_event_t* e) {
  lv_obj_t* sw = (lv_obj_t*)lv_event_get_user_data(e);
  if (lv_obj_has_state(sw, LV_STATE_CHECKED)) lv_obj_remove_state(sw, LV_STATE_CHECKED);
  else lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_send_event(sw, LV_EVENT_VALUE_CHANGED, nullptr);
}

lv_obj_t* switchRow(lv_obj_t* list, const char* text, bool on, lv_event_cb_t onChange, void* ctx) {
  lv_obj_t* row = listRow(list);
  rowBase(row, text);
  lv_obj_t* sw = lv_switch_create(row);
  lv_obj_set_size(sw, 40, 22);
  if (on) lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_add_event_cb(sw, onChange, LV_EVENT_VALUE_CHANGED, ctx);
  lv_obj_add_event_cb(row, switchRowClicked, LV_EVENT_CLICKED, sw);
  return sw;
}

lv_obj_t* sliderRow(lv_obj_t* list, const char* text, int min, int max, int value, lv_event_cb_t onChange,
                    void* ctx) {
  lv_obj_t* row = listRow(list);
  lv_obj_set_style_pad_column(row, theme::space(4), 0);
  rowBase(row, text);
  lv_obj_t* s = lv_slider_create(row);
  lv_obj_set_width(s, LV_PCT(50));
  lv_obj_set_height(s, 10);
  lv_obj_set_ext_click_area(s, theme::space(3));
  lv_slider_set_range(s, min, max);
  lv_slider_set_value(s, value, LV_ANIM_OFF);
  lv_obj_add_event_cb(s, onChange, LV_EVENT_VALUE_CHANGED, ctx);
  lv_obj_add_event_cb(s, onChange, LV_EVENT_RELEASED, ctx);
  return s;
}

lv_obj_t* chipRow(lv_obj_t* parent) {
  lv_obj_t* row = box(parent);
  lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, theme::space(2), 0);
  lv_obj_set_style_pad_hor(row, theme::SIDE_PAD, 0);
  // Under a header, whose margin is the gap above.
  lv_obj_set_style_pad_bottom(row, theme::space(1), 0);
  lv_obj_add_flag(row, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(row, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(row, LV_SCROLLBAR_MODE_OFF);
  return row;
}

lv_obj_t* chip(lv_obj_t* row, const char* text, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* c = pressable(row);
  lv_obj_add_style(c, theme::style(Style::Chip), 0);
  lv_obj_add_style(c, theme::style(Style::ChipOn), LV_STATE_CHECKED);
  lv_obj_set_size(c, LV_SIZE_CONTENT, 26);
  lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, ctx);
  lv_obj_center(label(c, Type::Small, Token::Text, text));
  return c;
}

const char* const STAR_ON = "\xE2\xAD\x90";

void setStar(lv_obj_t* l, bool on) {
  lv_obj_set_style_text_font(l, on ? theme::font(Type::Body) : theme::iconFont(18), 0);
  setColor(l, Token::TextDim);
  setText(l, on ? STAR_ON : theme::icon(theme::Icon::Star));
}

// Labels carry their own text color, so the checked look recolors it too.
void setChipChecked(lv_obj_t* c, bool on) {
  if (on) lv_obj_add_state(c, LV_STATE_CHECKED);
  else lv_obj_remove_state(c, LV_STATE_CHECKED);
  setColor(lv_obj_get_child(c, 0), on ? Token::OnAccent : Token::Text);
}

static const uint32_t FADE_MS = 150;

static void fadeOpa(void* obj, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)obj, (lv_opa_t)v, 0); }

static void fadedOut(lv_anim_t* a) {
  lv_obj_t* obj = (lv_obj_t*)lv_anim_get_user_data(a);
  lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_opa(obj, LV_OPA_COVER, 0);
}

void fadeShow(lv_obj_t* obj, bool show) {
  bool hidden = lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
  bool fading = lv_anim_get(obj, fadeOpa) != nullptr;
  if (show == !hidden && !fading) return;
  lv_opa_t from = lv_obj_get_style_opa(obj, LV_PART_MAIN);
  lv_anim_delete(obj, fadeOpa);
  if (show) {
    if (hidden) from = LV_OPA_TRANSP;
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, obj);
  lv_anim_set_exec_cb(&a, fadeOpa);
  lv_anim_set_values(&a, from, show ? LV_OPA_COVER : LV_OPA_TRANSP);
  lv_anim_set_duration(&a, FADE_MS);
  if (!show) {
    lv_anim_set_user_data(&a, obj);
    lv_anim_set_completed_cb(&a, fadedOut);
  }
  lv_anim_start(&a);
}

lv_obj_t* tab(lv_obj_t* parent, theme::Icon icon, const char* text, lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* t = bareButton(parent, onClick, ctx);
  lv_obj_set_style_radius(t, theme::radius(theme::Radius::Pill), 0);
  lv_obj_set_size(t, LV_SIZE_CONTENT, 30);
  lv_obj_set_style_min_width(t, 38, 0);
  lv_obj_set_style_pad_hor(t, theme::space(3), 0);
  lv_obj_set_style_pad_column(t, theme::space(2), 0);
  lv_obj_set_flex_flow(t, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(t, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  iconLabel(t, icon, 18, Token::TextDim);
  lv_obj_add_flag(label(t, Type::BodyStrong, Token::Accent, text), LV_OBJ_FLAG_HIDDEN);
  return t;
}

void setTabChecked(lv_obj_t* t, bool on) {
  if (on) lv_obj_add_style(t, theme::style(Style::Chip), 0);
  else lv_obj_remove_style(t, theme::style(Style::Chip), 0);
  setColor(lv_obj_get_child(t, 0), on ? Token::Accent : Token::TextDim);
  lv_obj_t* text = lv_obj_get_child(t, 1);
  if (on && !lv_obj_has_flag(t, LV_OBJ_FLAG_USER_2)) lv_obj_remove_flag(text, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(text, LV_OBJ_FLAG_HIDDEN);
}

// USER_2 marks a compact tab for setTabChecked. Flex never shrinks an item,
// and a centered row that overflows loses its first tab off the left edge,
// so compact tabs grow into equal shares of the row instead of each asking
// for a minimum.
void setTabCompact(lv_obj_t* t, bool compact) {
  if (compact) lv_obj_add_flag(t, LV_OBJ_FLAG_USER_2);
  else lv_obj_remove_flag(t, LV_OBJ_FLAG_USER_2);
  lv_obj_set_flex_grow(t, compact ? 1 : 0);
  lv_obj_set_style_min_width(t, compact ? 0 : 38, 0);
  lv_obj_set_style_pad_hor(t, theme::space(compact ? 0 : 3), 0);
}

lv_obj_t* actionButton(lv_obj_t* parent, theme::Icon icon, const char* text, bool accent,
                       lv_event_cb_t onClick, void* ctx) {
  lv_obj_t* b = newButton(parent, onClick, ctx);
  if (accent) lv_obj_add_style(b, theme::style(Style::AccentButton), 0);
  lv_obj_set_height(b, theme::ROW_H);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(b, theme::space(2), 0);
  Token fg = accent ? Token::OnAccent : Token::Text;
  iconLabel(b, icon, 18, fg);
  label(b, Type::BodyStrong, fg, text);
  return b;
}

void setAction(lv_obj_t* b, theme::Icon icon, const char* text) {
  setText(lv_obj_get_child(b, 0), theme::icon(icon));
  setText(lv_obj_get_child(b, 1), text);
}

void setCardInset(lv_obj_t* c, bool on) {
  if (on) lv_obj_add_style(c, theme::style(Style::Inset), 0);
  else lv_obj_remove_style(c, theme::style(Style::Inset), 0);
  lv_obj_set_style_radius(c, theme::radius(theme::Radius::Card), 0);
}

lv_obj_t* ring(lv_obj_t* parent, int size) {
  lv_obj_t* a = lv_arc_create(parent);
  lv_obj_set_size(a, size, size);
  lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE);
  lv_arc_set_rotation(a, 270);
  lv_arc_set_bg_angles(a, 0, 360);
  lv_arc_set_range(a, 0, 1000);
  lv_arc_set_value(a, 0);
  return a;
}

void setRing(lv_obj_t* a, int permille, bool calm) {
  if (lv_arc_get_value(a) != permille) lv_arc_set_value(a, permille);
  // USER_1 remembers which indicator style is on.
  bool isCalm = lv_obj_has_flag(a, LV_OBJ_FLAG_USER_1);
  if (calm == isCalm) return;
  if (calm) {
    lv_obj_add_style(a, theme::style(Style::RingCalm), LV_PART_INDICATOR);
    lv_obj_add_flag(a, LV_OBJ_FLAG_USER_1);
  } else {
    lv_obj_remove_style(a, theme::style(Style::RingCalm), LV_PART_INDICATOR);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_USER_1);
  }
}

lv_obj_t* wheel(lv_obj_t* parent, const char* options, int visibleRows) {
  lv_obj_t* w = lv_roller_create(parent);
  lv_roller_set_options(w, options, LV_ROLLER_MODE_NORMAL);
  lv_roller_set_visible_row_count(w, visibleRows);
  return w;
}

lv_obj_t* fillPill(lv_obj_t* parent, bool calm) {
  lv_obj_t* p = box(parent);
  lv_obj_add_style(p, theme::style(calm ? Style::CalmFill : Style::SwitchOn), 0);
  return p;
}

lv_obj_t* scrim() {
  lv_obj_t* s = box(lv_layer_top());
  lv_obj_set_size(s, LV_PCT(100), LV_PCT(100));
  lv_obj_add_style(s, theme::style(Style::Scrim), 0);
  lv_obj_add_flag(s, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(s, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  return s;
}

}  // namespace touch
}  // namespace mishmesh

#endif
