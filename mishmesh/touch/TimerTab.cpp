#ifdef MISHMESH_TOUCH_UI

#include "ClockTabs.h"
#include "Ui.h"
#include <Arduino.h>
#include <stdio.h>
#include <mishmesh/core/ClockText.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const int RING = 160;
static const int PRESET_MIN[] = {1, 3, 5, 10, 15, 30};
static const char* const PRESET_LABELS[] = {"1m", "3m", "5m", "10m", "15m", "30m"};

void TimerTab::build(lv_obj_t* body) {
  if (busy()) buildRunning(body);
  else buildIdle(body);
}

void TimerTab::buildIdle(lv_obj_t* body) {
  _ring = nullptr;
  lv_obj_t* digits = tappableCard(body, edit, this);
  lv_obj_set_width(digits, LV_PCT(100));
  lv_obj_set_flex_grow(digits, 1);
  _big = label(digits, Type::Display, Token::Text, "");
  lv_obj_center(_big);

  lv_obj_t* presets = box(body);
  lv_obj_set_size(presets, LV_PCT(100), LV_SIZE_CONTENT);
  // Six chips are too narrow for their labels at 240: two lines of three.
  bool tall = portrait();
  lv_obj_set_flex_flow(presets, tall ? LV_FLEX_FLOW_ROW_WRAP : LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(presets, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_set_style_pad_column(presets, theme::space(2), 0);
  lv_obj_set_style_pad_row(presets, theme::space(2), 0);
  for (int i = 0; i < PRESETS; i++) {
    _chips[i] = chip(presets, PRESET_LABELS[i], preset, this);
    lv_obj_set_user_data(_chips[i], (void*)(intptr_t)i);
    // A growing item gives up its width, and with it the wrap.
    if (tall) lv_obj_set_width(_chips[i], LV_PCT(31));
    else lv_obj_set_flex_grow(_chips[i], 1);
    lv_obj_set_height(_chips[i], 32);
  }

  lv_obj_t* start = actionButton(body, Icon::Play, "Start", true, toggle, this);
  lv_obj_set_width(start, LV_PCT(100));
}

// The ring on the left and a side column on the right, or in portrait the ring
// above it.
void TimerTab::buildRunning(lv_obj_t* body) {
  bool tall = portrait();
  lv_obj_t* row = box(body);
  lv_obj_set_size(row, LV_PCT(100), LV_PCT(100));
  lv_obj_set_flex_flow(row, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, theme::space(6), 0);
  lv_obj_set_style_pad_row(row, theme::space(3), 0);

  _ring = ring(row, RING);
  lv_obj_t* in = box(_ring);
  lv_obj_set_size(in, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_center(in);
  lv_obj_set_flex_flow(in, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(in, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(in, theme::space(1), 0);
  _big = label(in, Type::Numeral, Token::Text, "");
  _caption = label(in, Type::Small, Token::TextDim, "");

  lv_obj_t* side = box(row);
  lv_obj_set_height(side, LV_SIZE_CONTENT);
  if (tall) lv_obj_set_width(side, LV_PCT(100));
  else lv_obj_set_flex_grow(side, 1);
  lv_obj_set_flex_flow(side, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(side, theme::space(3), 0);

  _ringsAt = box(side);
  lv_obj_set_size(_ringsAt, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(_ringsAt, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_ringsAt, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_ringsAt, theme::space(2), 0);
  iconLabel(_ringsAt, Icon::Bell, 14, Token::TextDim);
  label(_ringsAt, Type::Small, Token::TextDim, "");
  buildActions(side);
}

// Pause and Reset: stacked full width beside the ring, side by side under it
// (a stack does not fit below the 160 px ring in portrait).
void TimerTab::buildActions(lv_obj_t* side) {
  lv_obj_t* at = side;
  if (portrait()) {
    at = box(side);
    lv_obj_set_size(at, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(at, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(at, theme::space(3), 0);
  }
  _primary = actionButton(at, Icon::Pause, "Pause", true, toggle, this);
  lv_obj_t* resetBtn = actionButton(at, Icon::Reset, "Reset", false, reset, this);
  if (at == side) {
    lv_obj_set_width(_primary, LV_PCT(100));
    lv_obj_set_width(resetBtn, LV_PCT(100));
  } else {
    lv_obj_set_flex_grow(_primary, 1);
    lv_obj_set_flex_grow(resetBtn, 1);
  }
}

void TimerTab::update(uint32_t now) {
  if (_ring != nullptr) {
    updateRunning(now);
    return;
  }
  ClockService& s = clockService();
  char buf[24];
  formatDurationSecs(buf, sizeof(buf), s.tmDurationSecs());
  setText(_big, buf);
  for (int i = 0; i < PRESETS; i++)
    setChipChecked(_chips[i], s.tmDurationSecs() == (uint32_t)PRESET_MIN[i] * 60u);
}

void TimerTab::updateRunning(uint32_t now) {
  ClockService& s = clockService();
  char buf[24];
  uint32_t left = s.tmRemainingMs(now);
  uint32_t total = s.tmDurationSecs() * 1000u;
  formatCountdown(buf, sizeof(buf), left);
  setText(_big, buf);
  setRing(_ring, total ? (int)((uint64_t)left * 1000u / total) : 0, false);
  if (s.tmPaused()) {
    setText(_caption, "Paused");
  } else {
    char of[16];
    formatDurationSecs(of, sizeof(of), s.tmDurationSecs());
    snprintf(buf, sizeof(buf), "of %s", of);
    setText(_caption, buf);
  }
  uint32_t epoch = _app != nullptr ? _app->epochSeconds() : 0;
  bool rings = s.tmRunning() && epoch != 0;
  lv_obj_set_flag(_ringsAt, LV_OBJ_FLAG_HIDDEN, !rings);
  if (rings) {
    LocalTime lt = applyTz(epoch + (left + 999u) / 1000u, _app->tzOffsetMinutes());
    char t[12];
    formatClock(t, sizeof(t), lt, _app->timeFormat12h());
    snprintf(buf, sizeof(buf), "Rings at %s", t);
    setText(lv_obj_get_child(_ringsAt, 1), buf);
  }
  if (s.tmRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, "Resume");
}

void TimerTab::toggle(lv_event_t* e) {
  TimerTab* self = (TimerTab*)lv_event_get_user_data(e);
  clockService().tmToggle(millis());
  self->_host->rebuild();
}

void TimerTab::reset(lv_event_t* e) {
  TimerTab* self = (TimerTab*)lv_event_get_user_data(e);
  clockService().tmReset();
  self->_host->rebuild();
}

void TimerTab::edit(lv_event_t* e) {
  TimerTab* self = (TimerTab*)lv_event_get_user_data(e);
  uint32_t secs = clockService().tmDurationSecs();
  Nav::WheelColumn cols[] = {
    {0, (int16_t)(ClockService::TIMER_MAX_SECS / 3600), (int16_t)(secs / 3600), "h", nullptr, false},
    {0, 59, (int16_t)((secs / 60) % 60), "min", nullptr, true},
    {0, 59, (int16_t)(secs % 60), "sec", nullptr, true},
  };
  self->_nav->openWheel("Timer", cols, 3, picked, self);
}

void TimerTab::picked(void* ctx, const int16_t* v) {
  (void)ctx;
  uint32_t secs = (uint32_t)v[0] * 3600u + (uint32_t)v[1] * 60u + (uint32_t)v[2];
  if (secs > ClockService::TIMER_MAX_SECS) secs = ClockService::TIMER_MAX_SECS;
  if (secs > 0) clockService().tmSetDurationSecs(secs);
}

void TimerTab::preset(lv_event_t* e) {
  TimerTab* self = (TimerTab*)lv_event_get_user_data(e);
  int i = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  clockService().tmSetDurationSecs((uint32_t)PRESET_MIN[i] * 60u);
  self->_host->refresh();
}

}  // namespace touch
}  // namespace mishmesh

#endif
