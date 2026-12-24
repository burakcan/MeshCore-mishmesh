#ifdef MISHMESH_TOUCH_UI

#include "ClockTabs.h"
#include "Ui.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ClockText.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

// Portrait stacks the readout, the laps and the actions in one column.
void StopwatchTab::build(lv_obj_t* body) {
  bool tall = portrait();
  lv_obj_t* row = box(body);
  lv_obj_set_size(row, LV_PCT(100), LV_PCT(100));
  lv_obj_set_flex_flow(row, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(row, theme::space(5), 0);

  lv_obj_t* left = row;
  if (tall) {
    lv_obj_set_style_pad_row(row, theme::space(3), 0);
  } else {
    left = box(row);
    lv_obj_set_height(left, LV_PCT(100));
    lv_obj_set_flex_grow(left, 1);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
  }
  lv_obj_set_flex_align(left, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  lv_obj_t* readout = box(left);
  lv_obj_set_size(readout, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(readout, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(readout, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_top(readout, theme::space(5), 0);
  lv_obj_t* digits = box(readout);
  lv_obj_set_size(digits, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(digits, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(digits, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  _big = label(digits, Type::Display, Token::Text, "");
  _tenths = label(digits, Type::Title, Token::TextDim, "");
  lv_obj_set_style_pad_bottom(_tenths, theme::space(2), 0);
  _lap = label(readout, Type::Small, Token::TextDim, "");

  lv_obj_t* actions = box(left);
  lv_obj_set_size(actions, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(actions, theme::space(2), 0);
  _secondary = actionButton(actions, Icon::Flag, "Lap", false, lapOrReset, this);
  lv_obj_set_flex_grow(_secondary, 5);
  _primary = actionButton(actions, Icon::Play, "Start", true, toggle, this);
  lv_obj_set_flex_grow(_primary, 6);   // "Resume" is tight beside the laps

  buildLaps(row);
  _lapsShown = -1;
}

void StopwatchTab::buildLaps(lv_obj_t* parent) {
  _laps = card(parent);
  if (portrait()) {
    lv_obj_set_width(_laps, LV_PCT(100));
    lv_obj_set_flex_grow(_laps, 1);
    lv_obj_move_to_index(_laps, 1);
  } else {
    lv_obj_set_size(_laps, 112, LV_PCT(100));
  }
  lv_obj_set_flex_flow(_laps, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_ver(_laps, theme::space(1), 0);
  lv_obj_add_flag(_laps, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(_laps, LV_DIR_VER);
}

void StopwatchTab::update(uint32_t now) {
  ClockService& s = clockService();
  uint32_t ms = s.swElapsedMs(now);
  // The tenths sit smaller beside the rest.
  char main[16], tenths[4] = "";
  formatStopwatch(main, sizeof(main), ms);
  char* dot = strchr(main, '.');
  if (dot != nullptr) {
    snprintf(tenths, sizeof(tenths), "%s", dot);
    *dot = '\0';
  }
  // Past an hour "H:MM:SS" is too wide for the display size beside the laps.
  setType(_big, ms >= 3600000u ? Type::Numeral : Type::Display);
  setText(_big, main);
  setText(_tenths, tenths);

  char buf[32] = "";
  if (s.swLapTotal() > 0) {
    char lap[16];
    formatStopwatch(lap, sizeof(lap), ms - s.swLapMs(0));
    snprintf(buf, sizeof(buf), "Lap %d  %s", s.swLapTotal() + 1, lap);
  }
  setText(_lap, buf);

  if (s.swRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, ms ? "Resume" : "Start");
  if (s.swRunning() || ms == 0) setAction(_secondary, Icon::Flag, "Lap");
  else setAction(_secondary, Icon::Reset, "Reset");
  lv_obj_set_state(_secondary, LV_STATE_DISABLED, ms == 0);
  updateLaps();
}

// Laps keep the elapsed time at each press; a lap's own length needs the one
// before it, which the newest-MAX_LAPS ring may have dropped.
void StopwatchTab::updateLaps() {
  ClockService& s = clockService();
  if (s.swLapTotal() == _lapsShown) return;
  _lapsShown = s.swLapTotal();
  lv_obj_clean(_laps);
  int n = s.swLapCount();
  lv_obj_set_flag(_laps, LV_OBJ_FLAG_HIDDEN, n == 0);
  uint32_t len[ClockService::MAX_LAPS];
  bool known[ClockService::MAX_LAPS];
  int knownCount = 0, best = -1, worst = -1;
  for (int i = 0; i < n; i++) {
    known[i] = i + 1 < n || s.swLapNumber(i) == 1;
    len[i] = s.swLapMs(i) - (i + 1 < n ? s.swLapMs(i + 1) : 0);
    if (!known[i]) continue;
    knownCount++;
    if (best < 0 || len[i] < len[best]) best = i;
    if (worst < 0 || len[i] > len[worst]) worst = i;
  }
  for (int i = 0; i < n; i++) {
    lv_obj_t* r = box(_laps);
    lv_obj_set_size(r, LV_PCT(100), 26);
    lv_obj_set_style_pad_hor(r, theme::space(4), 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    char num[6], t[16];
    snprintf(num, sizeof(num), "%d", s.swLapNumber(i));
    formatStopwatch(t, sizeof(t), known[i] ? len[i] : s.swLapMs(i));
    label(r, Type::Caption, Token::TextDim, num);
    Token c = Token::Text;
    if (knownCount >= 3 && i == best) c = Token::Accent;
    else if (knownCount >= 3 && i == worst) c = Token::Danger;
    else if (!known[i]) c = Token::TextDim;
    label(r, Type::Small, c, t);
  }
}

void StopwatchTab::toggle(lv_event_t* e) {
  StopwatchTab* self = (StopwatchTab*)lv_event_get_user_data(e);
  clockService().swToggle(millis());
  self->_host->refresh();
}

void StopwatchTab::lapOrReset(lv_event_t* e) {
  StopwatchTab* self = (StopwatchTab*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  if (s.swRunning()) s.swLap(millis());
  else s.swReset();
  self->_host->refresh();
}

}  // namespace touch
}  // namespace mishmesh

#endif
