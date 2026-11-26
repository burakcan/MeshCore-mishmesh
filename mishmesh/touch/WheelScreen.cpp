#ifdef MISHMESH_TOUCH_UI

#include "WheelScreen.h"
#include "Ui.h"
#include <stdio.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int VISIBLE_ROWS = 5;

static void fillOptions(char* out, int cap, const Nav::WheelColumn& c) {
  int len = 0;
  out[0] = '\0';
  for (int v = c.min; v <= c.max; v++) {
    char item[16];
    if (c.names != nullptr) snprintf(item, sizeof(item), "%s", c.names[v - c.min]);
    else snprintf(item, sizeof(item), c.pad2 ? "%02d" : "%d", v);
    int n = snprintf(out + len, cap - len, "%s%s", v == c.min ? "" : "\n", item);
    if (n <= 0 || len + n >= cap) break;
    len += n;
  }
}

lv_obj_t* WheelScreen::build(Nav* nav, const char* title, const Nav::WheelColumn* cols, int n,
                             Nav::WheelFn done, void* ctx) {
  _nav = nav;
  _done = done;
  _ctx = ctx;
  _n = n < MAX_COLUMNS ? n : MAX_COLUMNS;

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, title, backClicked, this);
  lv_obj_t* ok = accentButton(h, "Done", doneClicked, this);
  lv_obj_set_size(ok, LV_SIZE_CONTENT, 30);
  lv_obj_set_style_pad_hor(ok, theme::space(5), 0);
  lv_obj_set_style_margin_right(ok, theme::space(3), 0);

  lv_obj_t* row = box(scr);
  lv_obj_set_width(row, LV_PCT(100));
  lv_obj_set_flex_grow(row, 1);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, theme::space(2), 0);

  for (int i = 0; i < _n; i++) {
    _cols[i] = cols[i];
    fillOptions(_options[i], OPTIONS_MAX, _cols[i]);
    lv_obj_t* w = wheel(row, _options[i], VISIBLE_ROWS);
    int v = _cols[i].value;
    if (v < _cols[i].min) v = _cols[i].min;
    if (v > _cols[i].max) v = _cols[i].max;
    lv_roller_set_selected(w, (uint32_t)(v - _cols[i].min), LV_ANIM_OFF);
    _wheels[i] = w;
    if (_cols[i].unit != nullptr && _n < 5) label(row, Type::Small, Token::TextDim, _cols[i].unit);
  }
  sizeWheels();
  _screen = scr;
  lv_obj_add_event_cb(scr, screenTurned, LV_EVENT_SIZE_CHANGED, this);
  return scr;
}

// Five columns share 320 px; fewer get room for their unit beside them. At
// 240 five columns and three with units both fit at 42.
void WheelScreen::sizeWheels() {
  int width = portrait() ? 42 : _n >= 5 ? 54 : 64;
  for (int i = 0; i < _n; i++) lv_obj_set_width(_wheels[i], width);
}

// A wheel still sliding out shares this instance; only the current one is sized.
void WheelScreen::screenTurned(lv_event_t* e) {
  WheelScreen* self = (WheelScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e) && turned(e)) self->sizeWheels();
}

void WheelScreen::doneClicked(lv_event_t* e) {
  WheelScreen* self = (WheelScreen*)lv_event_get_user_data(e);
  int16_t values[MAX_COLUMNS];
  for (int i = 0; i < self->_n; i++)
    values[i] = (int16_t)(self->_cols[i].min + (int)lv_roller_get_selected(self->_wheels[i]));
  if (self->_done != nullptr) self->_done(self->_ctx, values);
  self->_nav->back();
}

void WheelScreen::backClicked(lv_event_t* e) { ((WheelScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
