#ifdef MISHMESH_TOUCH_UI

#include "CityPickerScreen.h"
#include "Ui.h"
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/core/WorldClock.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

// Children of a row, in the order makeRow() creates them.
enum { ROW_NAME, ROW_OFFSET, ROW_CHECK };

lv_obj_t* CityPickerScreen::build(Nav* nav, const char* title, Nav::CityMarkFn marked, Nav::CityFn pick,
                                  void* ctx) {
  _nav = nav;
  _marked = marked;
  _pick = pick;
  _ctx = ctx;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, title, backClicked, this);
  lv_obj_t* list = _list.create(scr, theme::ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::SIDE_PAD, 0);
  int n = worldCityCount();
  _list.setCount(n);
  // Open on the current choice, a row down so the one above shows.
  for (int i = 0; i < n; i++)
    if (_marked != nullptr && _marked(_ctx, i)) {
      _list.scrollToIndex(i > 0 ? i - 1 : 0, false, false);
      break;
    }
  return scr;
}

lv_obj_t* CityPickerScreen::makeRow(lv_obj_t* parent) {
  lv_obj_t* row = listRow(parent);
  lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* name = label(row, Type::Body, Token::Text, "");
  lv_obj_set_flex_grow(name, 1);
  lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
  label(row, Type::Small, Token::TextDim, "");
  iconLabel(row, Icon::Check, 18, Token::Accent);
  return row;
}

bool CityPickerScreen::fillRow(lv_obj_t* row, int index) {
  if (index < 0 || index >= worldCityCount()) return false;
  setText(lv_obj_get_child(row, ROW_NAME), worldCity(index).name);
  char off[16];
  formatOffset(off, sizeof(off), worldCity(index).baseOffsetMin);
  setText(lv_obj_get_child(row, ROW_OFFSET), off);
  lv_obj_t* check = lv_obj_get_child(row, ROW_CHECK);
  if (_marked != nullptr && _marked(_ctx, index)) lv_obj_remove_flag(check, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(check, LV_OBJ_FLAG_HIDDEN);
  return true;
}

void CityPickerScreen::rowClicked(int index) {
  if (_pick != nullptr) _pick(_ctx, index);
  _nav->back();
}

void CityPickerScreen::backClicked(lv_event_t* e) {
  ((CityPickerScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
