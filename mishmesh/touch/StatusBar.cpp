#ifdef MISHMESH_TOUCH_UI

#include "StatusBar.h"
#include "State.h"
#include "Ui.h"
#include "Wallpaper.h"

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int MAX_INDICATORS = 8;

void StatusBar::begin() {
  _root = box(lv_layer_top());
  lv_obj_set_size(_root, LV_PCT(100), theme::STATUS_BAR_H);
  lv_obj_set_style_pad_hor(_root, theme::SIDE_PAD, 0);
  lv_obj_set_flex_flow(_root, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_root, theme::space(2), 0);
  wallZone(_root);
  _name = label(_root, Type::Caption, Token::TextDim, "");
  _time = label(_root, Type::Caption, Token::TextDim, "");
  lv_label_bind_text(_time, state::clock(), nullptr);
  lv_obj_t* left[] = {_name, _time};
  for (lv_obj_t* l : left) {
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(theme::font(Type::Caption)));
  }
  _icons = box(_root);
  lv_obj_set_size(_icons, LV_SIZE_CONTENT, LV_PCT(100));
  lv_obj_set_flex_flow(_icons, LV_FLEX_FLOW_ROW_REVERSE);
  lv_obj_set_flex_align(_icons, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_icons, theme::space(2), 0);
  // Rebuilt only when the set changes, not every second.
  lv_subject_add_observer_obj(state::indicatorsChanged(), indicatorsChanged, _icons, this);
  _battery = label(_root, Type::Caption, Token::TextDim, "");
  lv_label_bind_text(_battery, state::battery(), nullptr);

  _hint = pullHandle(_root);
  lv_obj_add_flag(_hint, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_FLOATING));
  lv_obj_align(_hint, LV_ALIGN_TOP_MID, 0, 3);
  lv_obj_t* sized[] = {_root, _icons, _battery};
  for (lv_obj_t* o : sized) lv_obj_add_event_cb(o, resized, LV_EVENT_SIZE_CHANGED, this);
}

// Four icons reach the middle of a portrait bar; the hint is the one to go.
// Widths only: this runs inside the layout pass, before anything has moved.
void StatusBar::fitHint() {
  int32_t right = theme::SIDE_PAD + lv_obj_get_width(_battery) + theme::space(2) + lv_obj_get_width(_icons);
  bool fits = right + theme::space(1) < (lv_obj_get_width(_root) - lv_obj_get_width(_hint)) / 2;
  if (fits == lv_obj_has_flag(_hint, LV_OBJ_FLAG_HIDDEN)) lv_obj_set_flag(_hint, LV_OBJ_FLAG_HIDDEN, !fits);
}

void StatusBar::resized(lv_event_t* e) { ((StatusBar*)lv_event_get_user_data(e))->fitHint(); }

void StatusBar::show(bool shown) { lv_obj_set_flag(_root, LV_OBJ_FLAG_HIDDEN, !shown); }

void StatusBar::showName(const char* name) {
  setText(_name, name);
  lv_obj_remove_flag(_name, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(_time, LV_OBJ_FLAG_HIDDEN);
}

void StatusBar::showTime() {
  lv_obj_add_flag(_name, LV_OBJ_FLAG_HIDDEN);
  lv_obj_remove_flag(_time, LV_OBJ_FLAG_HIDDEN);
}

void StatusBar::setInk(bool onImage, bool refit) {
  if (onImage == _onImage && !refit) return;
  _onImage = onImage;
  Token dim = onImage ? Token::OnImageDim : Token::TextDim;
  setColor(_name, dim);
  setColor(_time, dim);
  setColor(_battery, dim);
  fillIndicators();
}

void StatusBar::indicatorsChanged(lv_observer_t* o, lv_subject_t* s) {
  (void)s;
  ((StatusBar*)lv_observer_get_user_data(o))->fillIndicators();
}

void StatusBar::fillIndicators() {
  static const theme::Icon ICON[] = {theme::Icon::VolumeOff, theme::Icon::Satellite, theme::Icon::Bluetooth,
                                     theme::Icon::Repeater, theme::Icon::Alarm, theme::Icon::Timer,
                                     theme::Icon::Pomodoro, theme::Icon::Stopwatch, theme::Icon::Wifi};
  IndicatorState ind[MAX_INDICATORS];
  int n = state::indicators(ind, MAX_INDICATORS);
  lv_obj_clean(_icons);
  for (int i = 0; i < n; i++) {
    theme::Icon icon = ICON[(int)ind[i].what];
    if (ind[i].what == Indicator::Bluetooth && ind[i].emphasised) icon = theme::Icon::BluetoothConnected;
    Token ink = ind[i].emphasised ? Token::Accent : _onImage ? Token::OnImageDim : Token::TextDim;
    iconLabel(_icons, icon, 14, ink);
  }
  if (_onImage) fitWallInk(_root);
}

}  // namespace touch
}  // namespace mishmesh

#endif
