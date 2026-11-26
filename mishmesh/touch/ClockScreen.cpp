#ifdef MISHMESH_TOUCH_UI

#include "ClockScreen.h"
#include "ClockSettingsScreen.h"
#include "Ui.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mishmesh/core/ClockText.h>
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const uint32_t TICK_MS = 50;
static const int RING = 160;
static const int PRESET_MIN[] = {1, 3, 5, 10, 15, 30};
static const int PRESET_COUNT = sizeof(PRESET_MIN) / sizeof(PRESET_MIN[0]);
static const char* const PRESET_LABELS[] = {"1m", "3m", "5m", "10m", "15m", "30m"};

struct TabDef {
  const char* label;
  Icon icon;
};
static const TabDef TABS[] = {
  {"Stopwatch", Icon::Stopwatch}, {"Timer", Icon::Timer}, {"Pomodoro", Icon::Pomodoro},
  {"Alarm", Icon::Alarm}, {"World", Icon::Globe},
};

// Children of a world clock card, in the order buildWorld() creates them.
enum { CITY_TOP, CITY_TIME, CITY_CAPTION };
enum { TOP_NAME, TOP_ICON };
enum { TIME_DIGITS, TIME_SUFFIX };

static bool touching() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
  return false;
}

static void fmtMinutes(char* out, size_t cap, uint32_t mins) {
  if (mins >= 60 && mins % 60) snprintf(out, cap, "%uh %um", (unsigned)(mins / 60), (unsigned)(mins % 60));
  else if (mins >= 60) snprintf(out, cap, "%uh", (unsigned)(mins / 60));
  else snprintf(out, cap, "%um", (unsigned)mins);
}

// formatClock() writes "2:09 PM" in 12h mode; the digit fonts have no
// letters, so the suffix goes in its own label.
static void splitClock(const LocalTime& lt, bool fmt12h, char* digits, size_t cap, const char*& suffix) {
  formatClock(digits, cap, lt, fmt12h);
  suffix = "";
  char* sp = strchr(digits, ' ');
  if (sp != nullptr) {
    *sp = '\0';
    suffix = lt.hour < 12 ? "AM" : "PM";
  }
}

static void showIf(lv_obj_t* obj, bool show) {
  if (show) lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

static void setEnabled(lv_obj_t* obj, bool on) {
  if (on) lv_obj_remove_state(obj, LV_STATE_DISABLED);
  else lv_obj_add_state(obj, LV_STATE_DISABLED);
}

bool ClockScreen::keepOnWake() const {
  ClockService& s = clockService();
  return (_tab == Stopwatch && s.swRunning()) || (_tab == Timer && (s.tmRunning() || s.tmPaused())) ||
         (_tab == Pomodoro && s.pmActive());
}

lv_obj_t* ClockScreen::build(AppServices* app, sound::SoundEngine* sound, Nav* nav) {
  _app = app;
  _sound = sound;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);

  // The header's title gives way to the tabs.
  lv_obj_t* h = header(scr, "", backClicked, this);
  lv_obj_delete(lv_obj_get_child(h, 1));
  lv_obj_t* tabs = box(h);
  lv_obj_set_height(tabs, LV_PCT(100));
  lv_obj_set_flex_grow(tabs, 1);
  lv_obj_set_flex_flow(tabs, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(tabs, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  for (int i = 0; i < TAB_COUNT; i++) {
    _tabs[i] = tab(tabs, TABS[i].icon, TABS[i].label, tabClicked, this);
    lv_obj_set_user_data(_tabs[i], (void*)(intptr_t)i);
  }
  fitTabs();
  headerAction(h, Icon::Settings, settingsClicked, this);

  _body = box(scr);
  lv_obj_set_width(_body, LV_PCT(100));
  lv_obj_set_flex_grow(_body, 1);
  lv_obj_set_style_pad_hor(_body, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_top(_body, theme::space(3), 0);
  lv_obj_set_style_pad_bottom(_body, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_row(_body, theme::space(3), 0);
  lv_obj_set_flex_flow(_body, LV_FLEX_FLOW_COLUMN);

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // The body follows through shape() on the next tick.
  lv_obj_add_event_cb(scr, screenTurned, LV_EVENT_SIZE_CHANGED, this);
  fill();
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, TICK_MS, this);
  return scr;
}

uint32_t ClockScreen::shape() const {
  ClockService& s = clockService();
  bool timer = s.tmRunning() || s.tmPaused();
  bool fmt12h = _app != nullptr && _app->timeFormat12h();
  return (uint32_t)_tab | (timer ? 1u << 4 : 0) | (s.pmActive() ? 1u << 5 : 0) | ((uint32_t)s.cityCount() << 6) |
         (fmt12h ? 1u << 10 : 0) | (portrait() ? 1u << 11 : 0);
}

// Five tabs with a label on the checked one, back and gear fill 320 px; at
// 240 the tabs go icon only.
void ClockScreen::fitTabs() {
  for (int i = 0; i < TAB_COUNT; i++) {
    setTabCompact(_tabs[i], portrait());
    setTabChecked(_tabs[i], i == _tab);
  }
}

void ClockScreen::screenTurned(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e) && turned(e)) self->fitTabs();
}

void ClockScreen::fill() {
  lv_obj_clean(_body);
  _big = _small = _caption = _primary = _secondary = _ring = _phase = _laps = _dots = _switch = nullptr;
  memset(_chips, 0, sizeof(_chips));
  memset(_cities, 0, sizeof(_cities));
  _lapsShown = -1;
  ClockService& s = clockService();
  switch (_tab) {
    case Stopwatch: buildStopwatch(); break;
    case Timer:
      if (s.tmRunning() || s.tmPaused()) buildTimerRunning();
      else buildTimerIdle();
      break;
    case Pomodoro:
      if (s.pmActive()) buildPomodoroRunning();
      else buildPomodoroIdle();
      break;
    case Alarm: buildAlarm(); break;
    case World: buildWorld(); break;
  }
  _shape = shape();
  _dirty = false;
  update();
}

void ClockScreen::update() {
  uint32_t now = millis();
  switch (_tab) {
    case Stopwatch: updateStopwatch(now); break;
    case Timer: updateTimer(now); break;
    case Pomodoro: updatePomodoro(now); break;
    case Alarm: updateAlarm(); break;
    case World: updateWorld(); break;
  }
}

// The body around a ring: the ring on the left and a side column on the
// right, or in portrait the ring above it.
lv_obj_t* ClockScreen::ringRow() {
  bool tall = portrait();
  lv_obj_t* row = box(_body);
  lv_obj_set_size(row, LV_PCT(100), LV_PCT(100));
  lv_obj_set_flex_flow(row, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(row, theme::space(6), 0);
  lv_obj_set_style_pad_row(row, theme::space(3), 0);
  return row;
}

lv_obj_t* ClockScreen::sideColumn(lv_obj_t* parent) {
  lv_obj_t* col = box(parent);
  lv_obj_set_height(col, LV_SIZE_CONTENT);
  if (portrait()) lv_obj_set_width(col, LV_PCT(100));
  else lv_obj_set_flex_grow(col, 1);
  lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(col, theme::space(3), 0);
  return col;
}

// Pause and Reset: stacked full width beside a ring, side by side under one
// (a stack does not fit below the 160 px ring in portrait).
void ClockScreen::ringActions(lv_obj_t* side, lv_event_cb_t toggle, lv_event_cb_t reset) {
  lv_obj_t* at = side;
  if (portrait()) {
    at = box(side);
    lv_obj_set_size(at, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(at, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(at, theme::space(3), 0);
  }
  _primary = actionButton(at, Icon::Pause, "Pause", true, toggle, this);
  _secondary = actionButton(at, Icon::Reset, "Reset", false, reset, this);
  if (at == side) {
    lv_obj_set_width(_primary, LV_PCT(100));
    lv_obj_set_width(_secondary, LV_PCT(100));
  } else {
    lv_obj_set_flex_grow(_primary, 1);
    lv_obj_set_flex_grow(_secondary, 1);
  }
}

lv_obj_t* ClockScreen::buildRing(lv_obj_t* parent) {
  _ring = ring(parent, RING);
  lv_obj_t* in = box(_ring);
  lv_obj_set_size(in, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_center(in);
  lv_obj_set_flex_flow(in, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(in, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(in, theme::space(1), 0);
  return in;
}

// Portrait stacks the readout, the laps and the actions in one column.
void ClockScreen::buildStopwatch() {
  bool tall = portrait();
  lv_obj_t* row = box(_body);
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
  _small = label(digits, Type::Title, Token::TextDim, "");
  lv_obj_set_style_pad_bottom(_small, theme::space(2), 0);
  _caption = label(readout, Type::Small, Token::TextDim, "");

  lv_obj_t* actions = box(left);
  lv_obj_set_size(actions, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(actions, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(actions, theme::space(3), 0);
  _secondary = actionButton(actions, Icon::Flag, "Lap", false, swSecondary, this);
  lv_obj_set_flex_grow(_secondary, 1);
  _primary = actionButton(actions, Icon::Play, "Start", true, swPrimary, this);
  lv_obj_set_flex_grow(_primary, 1);

  _laps = card(row);
  if (tall) {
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

void ClockScreen::updateStopwatch(uint32_t now) {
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
  setText(_small, tenths);

  char buf[32] = "";
  if (s.swLapTotal() > 0) {
    char lap[16];
    formatStopwatch(lap, sizeof(lap), ms - s.swLapMs(0));
    snprintf(buf, sizeof(buf), "Lap %d  %s", s.swLapTotal() + 1, lap);
  }
  setText(_caption, buf);

  if (s.swRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, ms ? "Resume" : "Start");
  if (s.swRunning() || ms == 0) setAction(_secondary, Icon::Flag, "Lap");
  else setAction(_secondary, Icon::Reset, "Reset");
  setEnabled(_secondary, ms != 0);
  updateLaps();
}

// Laps keep the elapsed time at each press; a lap's own length needs the one
// before it, which the newest-MAX_LAPS ring may have dropped.
void ClockScreen::updateLaps() {
  ClockService& s = clockService();
  if (s.swLapTotal() == _lapsShown) return;
  _lapsShown = s.swLapTotal();
  lv_obj_clean(_laps);
  int n = s.swLapCount();
  showIf(_laps, n > 0);
  uint32_t len[MAX_LAP_ROWS];
  bool known[MAX_LAP_ROWS];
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

void ClockScreen::buildTimerIdle() {
  lv_obj_t* digits = tappableCard(_body, tmEdit, this);
  lv_obj_set_width(digits, LV_PCT(100));
  lv_obj_set_flex_grow(digits, 1);
  _big = label(digits, Type::Display, Token::Text, "");
  lv_obj_center(_big);

  lv_obj_t* presets = box(_body);
  lv_obj_set_size(presets, LV_PCT(100), LV_SIZE_CONTENT);
  // Six chips are too narrow for their labels at 240: two lines of three.
  bool tall = portrait();
  lv_obj_set_flex_flow(presets, tall ? LV_FLEX_FLOW_ROW_WRAP : LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(presets, theme::space(2), 0);
  lv_obj_set_style_pad_row(presets, theme::space(2), 0);
  for (int i = 0; i < PRESET_COUNT; i++) {
    _chips[i] = chip(presets, PRESET_LABELS[i], tmPreset, this);
    lv_obj_set_user_data(_chips[i], (void*)(intptr_t)i);
    if (tall) lv_obj_set_width(_chips[i], LV_PCT(30));
    lv_obj_set_flex_grow(_chips[i], 1);
    lv_obj_set_height(_chips[i], 32);
  }

  _primary = actionButton(_body, Icon::Play, "Start", true, tmToggle, this);
  lv_obj_set_width(_primary, LV_PCT(100));
}

void ClockScreen::buildTimerRunning() {
  lv_obj_t* row = ringRow();
  lv_obj_t* in = buildRing(row);
  _big = label(in, Type::Numeral, Token::Text, "");
  _caption = label(in, Type::Small, Token::TextDim, "");

  lv_obj_t* side = sideColumn(row);
  _small = box(side);
  lv_obj_set_size(_small, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(_small, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_small, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_small, theme::space(2), 0);
  iconLabel(_small, Icon::Bell, 14, Token::TextDim);
  label(_small, Type::Small, Token::TextDim, "");
  ringActions(side, tmToggle, tmReset);
}

void ClockScreen::updateTimer(uint32_t now) {
  ClockService& s = clockService();
  char buf[24];
  if (_ring == nullptr) {
    formatDurationSecs(buf, sizeof(buf), s.tmDurationSecs());
    setText(_big, buf);
    for (int i = 0; i < PRESET_COUNT; i++)
      setChipChecked(_chips[i], s.tmDurationSecs() == (uint32_t)PRESET_MIN[i] * 60u);
    return;
  }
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
  showIf(_small, rings);
  if (rings) {
    LocalTime lt = applyTz(epoch + (left + 999u) / 1000u, _app->tzOffsetMinutes());
    char t[12];
    formatClock(t, sizeof(t), lt, _app->timeFormat12h());
    snprintf(buf, sizeof(buf), "Rings at %s", t);
    setText(lv_obj_get_child(_small, 1), buf);
  }
  if (s.tmRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, "Resume");
}

void ClockScreen::buildPomodoroIdle() {
  ClockService& s = clockService();
  static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static const int32_t ROWS[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static const int32_t TALL[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  // 2x2 in portrait: a quarter of 240 is too narrow for the tiles.
  bool tall = portrait();
  int cols = tall ? 2 : 4;
  lv_obj_t* grid = box(_body);
  lv_obj_set_width(grid, LV_PCT(100));
  lv_obj_set_flex_grow(grid, 1);
  lv_obj_set_style_pad_column(grid, theme::space(2), 0);
  lv_obj_set_style_pad_row(grid, theme::space(2), 0);
  lv_obj_set_grid_dsc_array(grid, tall ? TALL : COLS, tall ? TALL : ROWS);
  for (int i = 0; i < POMO_FIELD_COUNT; i++) {
    lv_obj_t* t = tappableCard(grid, pmTile, this);
    lv_obj_set_user_data(t, (void*)(intptr_t)i);
    lv_obj_set_grid_cell(t, LV_GRID_ALIGN_STRETCH, i % cols, 1, LV_GRID_ALIGN_STRETCH, i / cols, 1);
    lv_obj_set_flex_flow(t, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(t, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(t, theme::space(3), 0);
    lv_obj_set_style_pad_row(t, theme::space(1), 0);
    oneLine(label(t, Type::Caption, Token::TextDim, pomoField(i).label));
    char v[8];
    formatPomoField(v, sizeof(v), i);
    label(t, Type::Title, Token::Text, v);
  }

  // The whole set at a glance: N focus blocks, short breaks between, then the
  // long break, each as long as it lasts.
  lv_obj_t* strip = box(_body);
  lv_obj_set_size(strip, LV_PCT(100), 14);
  lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(strip, 3, 0);
  int n = s.pmSetCount();
  for (int b = 0; b < n; b++) {
    lv_obj_t* f = fillPill(strip, false);
    lv_obj_set_height(f, 6);
    lv_obj_set_flex_grow(f, s.pmFocusMin());
    lv_obj_t* r = fillPill(strip, true);
    lv_obj_set_height(r, 6);
    lv_obj_set_flex_grow(r, b + 1 < n ? s.pmShortMin() : s.pmLongMin());
  }
  char total[16];
  fmtMinutes(total, sizeof(total), (uint32_t)n * s.pmFocusMin() + (uint32_t)(n - 1) * s.pmShortMin() + s.pmLongMin());
  lv_obj_set_style_margin_left(label(strip, Type::Caption, Token::TextDim, total), theme::space(2), 0);

  // Portrait has no room for the switch card beside Start: one above the other.
  lv_obj_t* bottom = box(_body);
  lv_obj_set_size(bottom, LV_PCT(100), tall ? LV_SIZE_CONTENT : theme::ROW_H);
  lv_obj_set_flex_flow(bottom, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(bottom, theme::space(3), 0);
  lv_obj_set_style_pad_row(bottom, theme::space(3), 0);
  lv_obj_t* autoCard = tappableCard(bottom, pmAutoCard, this);
  if (tall) {
    lv_obj_set_size(autoCard, LV_PCT(100), theme::ROW_H);
  } else {
    lv_obj_set_height(autoCard, LV_PCT(100));
    lv_obj_set_flex_grow(autoCard, 1);
  }
  lv_obj_set_style_pad_hor(autoCard, theme::space(4), 0);
  lv_obj_set_flex_flow(autoCard, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(autoCard, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(autoCard, Type::Body, Token::Text, "Auto-advance");
  _switch = lv_switch_create(autoCard);
  lv_obj_set_size(_switch, 40, 22);
  if (s.pmAutoAdvance()) lv_obj_add_state(_switch, LV_STATE_CHECKED);
  lv_obj_add_event_cb(_switch, pmAuto, LV_EVENT_VALUE_CHANGED, this);
  _primary = actionButton(bottom, Icon::Play, "Start", true, pmToggle, this);
  lv_obj_set_width(_primary, tall ? LV_PCT(100) : 112);
}

void ClockScreen::buildPomodoroRunning() {
  ClockService& s = clockService();
  lv_obj_t* row = ringRow();
  lv_obj_t* in = buildRing(row);
  _phase = label(in, Type::Caption, Token::Accent, "");
  _big = label(in, Type::Numeral, Token::Text, "");
  _dots = box(in);
  lv_obj_set_size(_dots, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(_dots, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(_dots, theme::space(1), 0);
  for (int i = 0; i < s.pmSetCount(); i++) lv_obj_set_size(fillPill(_dots, false), 8, 8);

  lv_obj_t* side = sideColumn(row);
  lv_obj_t* text = box(side);
  lv_obj_set_size(text, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  _small = label(text, Type::BodyStrong, Token::Text, "");
  _caption = label(text, Type::Small, Token::TextDim, "");
  ringActions(side, pmToggle, pmReset);
}

void ClockScreen::updatePomodoro(uint32_t now) {
  ClockService& s = clockService();
  if (_ring == nullptr) {
    if (_switch != nullptr && s.pmAutoAdvance() != lv_obj_has_state(_switch, LV_STATE_CHECKED)) {
      if (s.pmAutoAdvance()) lv_obj_add_state(_switch, LV_STATE_CHECKED);
      else lv_obj_remove_state(_switch, LV_STATE_CHECKED);
    }
    return;
  }
  PomoPhase p = s.pmPhase();
  bool rest = p == PomoPhase::ShortBreak || p == PomoPhase::LongBreak;
  setText(_phase, pomoPhaseWord(p));
  setColor(_phase, rest ? Token::Calm : Token::Accent);
  char buf[32];
  formatCountdown(buf, sizeof(buf), s.pmRemainingMs(now));
  setText(_big, buf);
  uint8_t pct = s.pmElapsedPct(now);
  setRing(_ring, (100 - pct) * 10, rest);

  int block = s.pmBlock();
  for (int i = 0; i < (int)lv_obj_get_child_count(_dots); i++) {
    // Done blocks full, the one in progress half, the rest faint.
    lv_opa_t o = i < block - 1 || (i == block - 1 && rest) ? LV_OPA_COVER : i == block - 1 ? LV_OPA_60 : LV_OPA_20;
    lv_obj_set_style_opa(lv_obj_get_child(_dots, i), o, 0);
  }
  snprintf(buf, sizeof(buf), "Block %d of %u", block, (unsigned)s.pmSetCount());
  setText(_small, buf);
  buf[0] = '\0';
  if (p == PomoPhase::Focus && block < s.pmSetCount())
    snprintf(buf, sizeof(buf), "Next: Short break %um", (unsigned)s.pmShortMin());
  else if (p == PomoPhase::Focus)
    snprintf(buf, sizeof(buf), "Next: Long break %um", (unsigned)s.pmLongMin());
  else if (p == PomoPhase::ShortBreak)
    snprintf(buf, sizeof(buf), "Next: Focus %um", (unsigned)s.pmFocusMin());
  setText(_caption, buf);

  // Without auto-advance each phase waits, armed, for Start.
  if (s.pmRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, pct == 0 ? "Start" : "Resume");
}

void ClockScreen::buildAlarm() {
  // The display digits, suffix and switch need ~240 px; portrait has 216.
  bool tall = portrait();
  lv_obj_t* c = tappableCard(_body, alEdit, this);
  lv_obj_set_size(c, LV_PCT(100), 100);
  lv_obj_set_style_pad_hor(c, theme::space(tall ? 4 : 6), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* left = box(c);
  lv_obj_set_height(left, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(left, 1);
  lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(left, theme::space(1), 0);
  lv_obj_t* time = box(left);
  lv_obj_set_size(time, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(time, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(time, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(time, theme::space(2), 0);
  _big = label(time, tall ? Type::Numeral : Type::Display, Token::Text, "");
  _small = label(time, Type::Title, Token::TextDim, "");
  lv_obj_set_style_pad_bottom(_small, theme::space(tall ? 1 : 3), 0);
  _caption = label(left, Type::Small, Token::Accent, "");
  _switch = lv_switch_create(c);
  lv_obj_set_size(_switch, 52, 30);
  if (clockService().alarmEnabled()) lv_obj_add_state(_switch, LV_STATE_CHECKED);
  lv_obj_add_event_cb(_switch, alSwitched, LV_EVENT_VALUE_CHANGED, this);

  lv_obj_t* list = box(_body);
  lv_obj_set_size(list, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  _primary = settingsRow(list, "Alarm sound", alSound, this, true);
  _secondary = settingsRow(list, "Alarm volume", alVolume, this, true);
}

void ClockScreen::updateAlarm() {
  ClockService& s = clockService();
  LocalTime lt{};
  lt.hour = s.alarmHour();
  lt.minute = s.alarmMinute();
  char digits[12];
  const char* suffix;
  splitClock(lt, _app != nullptr && _app->timeFormat12h(), digits, sizeof(digits), suffix);
  setText(_big, digits);
  setText(_small, suffix);

  char buf[28] = "";
  if (_app != nullptr) formatAlarmStatus(buf, sizeof(buf), _app->epochSeconds(), _app->tzOffsetMinutes());
  setText(_caption, buf[0] ? buf : "Off");
  setColor(_caption, s.alarmEnabled() ? Token::Accent : Token::TextDim);
  if (s.alarmEnabled() != lv_obj_has_state(_switch, LV_STATE_CHECKED)) {
    if (s.alarmEnabled()) lv_obj_add_state(_switch, LV_STATE_CHECKED);
    else lv_obj_remove_state(_switch, LV_STATE_CHECKED);
  }
  setText(rowValue(_primary), sound::clockToneName(s.alarmToneIdx()));
  setText(rowValue(_secondary), ringVolumeName(s.alarmVolume()));
}

void ClockScreen::buildWorld() {
  ClockService& s = clockService();
  static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static const int32_t ROWS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static const int32_t TALL_COLS[] = {LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  static const int32_t TALL_ROWS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
  // Portrait: half of 240 is narrower than a time, so one city per row with
  // the time on the right (see wideCard()).
  static_assert(ClockService::MAX_CITIES <= 4, "the World grids hold four cards");
  bool tall = portrait();
  int cols = tall ? 1 : 2;
  lv_obj_t* grid = box(_body);
  lv_obj_set_size(grid, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_pad_row(grid, theme::space(3), 0);
  lv_obj_set_style_pad_column(grid, theme::space(3), 0);
  lv_obj_set_grid_dsc_array(grid, tall ? TALL_COLS : COLS, tall ? TALL_ROWS : ROWS);
  int n = s.cityCount();
  for (int i = 0; i < n; i++) {
    lv_obj_t* c = tappableCard(grid, cityClicked, this);
    _cities[i] = c;
    lv_obj_set_user_data(c, (void*)(intptr_t)i);
    lv_obj_set_grid_cell(c, LV_GRID_ALIGN_STRETCH, i % cols, 1, LV_GRID_ALIGN_STRETCH, i / cols, 1);
    lv_obj_set_style_pad_hor(c, theme::space(tall ? 4 : 5), 0);
    lv_obj_set_style_pad_ver(c, theme::space(3), 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t* top = box(c);
    lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* name = label(top, Type::BodyStrong, Token::Text, worldCity(s.cityAt(i)).name);
    lv_obj_set_flex_grow(name, 1);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    iconLabel(top, Icon::Sun, 14, Token::TextDim);
    lv_obj_t* time = box(c);
    lv_obj_set_size(time, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(time, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(time, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(time, theme::space(1), 0);
    label(time, Type::Numeral, Token::Text, "");
    lv_obj_set_style_pad_bottom(label(time, Type::Small, Token::TextDim, ""), theme::space(1), 0);
    label(c, Type::Caption, Token::TextDim, "");
    if (tall) wideCard(c);
  }
  if (n < ClockService::MAX_CITIES) {
    lv_obj_t* add = tappableCard(grid, cityAdd, this);
    lv_obj_set_grid_cell(add, LV_GRID_ALIGN_STRETCH, n % cols, 1, LV_GRID_ALIGN_STRETCH, n / cols, 1);
    lv_obj_set_flex_flow(add, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(add, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(add, theme::space(1), 0);
    setCardInset(add, true);
    iconLabel(add, Icon::Plus, 18, Token::TextDim);
    label(add, Type::Small, Token::TextDim, "Add city");
  }
}

// A city card on one row: name over caption on the left, the time on the
// right across both. The children keep buildWorld()'s order.
void ClockScreen::wideCard(lv_obj_t* c) {
  static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
  static const int32_t ROWS[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
  lv_obj_set_grid_dsc_array(c, COLS, ROWS);
  lv_obj_set_grid_align(c, LV_GRID_ALIGN_STRETCH, LV_GRID_ALIGN_SPACE_EVENLY);
  lv_obj_set_style_pad_column(c, theme::space(3), 0);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_TOP), LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_TIME), LV_GRID_ALIGN_END, 1, 1, LV_GRID_ALIGN_CENTER, 0, 2);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_CAPTION), LV_GRID_ALIGN_START, 0, 1, LV_GRID_ALIGN_CENTER, 1, 1);
}

void ClockScreen::updateWorld() {
  ClockService& s = clockService();
  uint32_t epoch = _app != nullptr ? _app->epochSeconds() : 0;
  bool fmt12h = _app != nullptr && _app->timeFormat12h();
  int16_t hereOff = _app != nullptr ? _app->tzOffsetMinutes() : 0;
  for (int i = 0; i < s.cityCount() && _cities[i] != nullptr; i++) {
    lv_obj_t* c = _cities[i];
    lv_obj_t* time = lv_obj_get_child(c, CITY_TIME);
    lv_obj_t* caption = lv_obj_get_child(c, CITY_CAPTION);
    if (epoch == 0) {
      setText(lv_obj_get_child(time, TIME_DIGITS), "--:--");
      setText(lv_obj_get_child(time, TIME_SUFFIX), "");
      setText(caption, "");
      continue;
    }
    int16_t off = worldCityOffsetNow(s.cityAt(i), epoch);
    LocalTime lt = applyTz(epoch, off);
    char digits[12];
    const char* suffix;
    splitClock(lt, fmt12h, digits, sizeof(digits), suffix);
    setText(lv_obj_get_child(time, TIME_DIGITS), digits);
    setText(lv_obj_get_child(time, TIME_SUFFIX), suffix);

    bool night = lt.hour < 6 || lt.hour >= 18;
    bool wasNight = lv_obj_has_flag(c, LV_OBJ_FLAG_USER_1);
    if (night != wasNight) {
      setCardInset(c, night);
      if (night) lv_obj_add_flag(c, LV_OBJ_FLAG_USER_1);
      else lv_obj_remove_flag(c, LV_OBJ_FLAG_USER_1);
    }
    setText(lv_obj_get_child(lv_obj_get_child(c, CITY_TOP), TOP_ICON), theme::icon(night ? Icon::Moon : Icon::Sun));

    int diff = off - hereOff;
    char rel[16];
    if (diff == 0) snprintf(rel, sizeof(rel), "Same time");
    else if (diff % 60) snprintf(rel, sizeof(rel), "%c%dh%02d", diff > 0 ? '+' : '-', abs(diff) / 60, abs(diff) % 60);
    else snprintf(rel, sizeof(rel), "%c%dh", diff > 0 ? '+' : '-', abs(diff) / 60);
    int shift = worldCityDayShift(epoch, off, hereOff);
    const char* day = shift > 0 ? ", tomorrow" : shift < 0 ? ", yesterday" : "";
    char buf[32];
    snprintf(buf, sizeof(buf), "%s%s", rel, day);
    setText(caption, buf);
  }
}

void ClockScreen::tabClicked(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  int t = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (t == self->_tab) return;
  self->_tab = (uint8_t)t;
  for (int i = 0; i < TAB_COUNT; i++) setTabChecked(self->_tabs[i], i == t);
  self->fill();
}

void ClockScreen::settingsClicked(lv_event_t* e) {
  ((ClockScreen*)lv_event_get_user_data(e))->_nav->openClockSettings();
}

void ClockScreen::backClicked(lv_event_t* e) { ((ClockScreen*)lv_event_get_user_data(e))->_nav->back(); }

// A change of layout waits for the next tick: rebuilding inside a button's
// own click would delete it under LVGL. Nor is it rebuilt under a finger.
void ClockScreen::tick(lv_timer_t* t) {
  ClockScreen* self = (ClockScreen*)lv_timer_get_user_data(t);
  if (self->_screen == nullptr) return;
  if ((self->_dirty || self->shape() != self->_shape) && !touching()) self->fill();
  else self->update();
}

void ClockScreen::deleted(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void ClockScreen::swPrimary(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  clockService().swToggle(millis());
  self->update();
}

void ClockScreen::swSecondary(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  if (s.swRunning()) s.swLap(millis());
  else s.swReset();
  self->update();
}

void ClockScreen::tmToggle(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  clockService().tmToggle(millis());
  self->_dirty = true;
}

void ClockScreen::tmReset(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  clockService().tmReset();
  self->_dirty = true;
}

void ClockScreen::tmEdit(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  uint32_t secs = clockService().tmDurationSecs();
  Nav::WheelColumn cols[] = {
    {0, (int16_t)(ClockService::TIMER_MAX_SECS / 3600), (int16_t)(secs / 3600), "h", nullptr, false},
    {0, 59, (int16_t)((secs / 60) % 60), "min", nullptr, true},
    {0, 59, (int16_t)(secs % 60), "sec", nullptr, true},
  };
  self->_nav->openWheel("Timer", cols, 3, tmPicked, self);
}

void ClockScreen::tmPicked(void* ctx, const int16_t* v) {
  (void)ctx;
  uint32_t secs = (uint32_t)v[0] * 3600u + (uint32_t)v[1] * 60u + (uint32_t)v[2];
  if (secs > ClockService::TIMER_MAX_SECS) secs = ClockService::TIMER_MAX_SECS;
  if (secs > 0) clockService().tmSetDurationSecs(secs);
}

void ClockScreen::tmPreset(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  int i = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  clockService().tmSetDurationSecs((uint32_t)PRESET_MIN[i] * 60u);
  self->update();
}

void ClockScreen::pmToggle(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  if (s.pmActive()) s.pmToggle(millis());
  else s.pmStart(millis());
  self->_dirty = true;
}

void ClockScreen::pmReset(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  clockService().pmReset();
  self->_dirty = true;
}

void ClockScreen::pmTile(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  int row = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  const PomoFieldDef& f = pomoField(row);
  self->_pmRow = row;
  Nav::WheelColumn col = {f.min, f.max, pomoFieldValue(row), f.minutes ? "min" : nullptr, nullptr, false};
  self->_nav->openWheel(f.title, &col, 1, pmPicked, self);
}

void ClockScreen::pmPicked(void* ctx, const int16_t* v) {
  setPomoFieldValue(((ClockScreen*)ctx)->_pmRow, (uint8_t)v[0]);
}

void ClockScreen::pmAuto(lv_event_t* e) {
  bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  clockService().setPmAutoAdvance(on);
}

// A tap anywhere on the card flips the switch, as if the switch was tapped.
void ClockScreen::pmAutoCard(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  lv_obj_t* sw = self->_switch;
  if (sw == nullptr) return;
  if (lv_obj_has_state(sw, LV_STATE_CHECKED)) lv_obj_remove_state(sw, LV_STATE_CHECKED);
  else lv_obj_add_state(sw, LV_STATE_CHECKED);
  lv_obj_send_event(sw, LV_EVENT_VALUE_CHANGED, nullptr);
}

static const char* const AMPM[] = {"AM", "PM"};

void ClockScreen::alEdit(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  int h = s.alarmHour();
  if (self->_app != nullptr && self->_app->timeFormat12h()) {
    Nav::WheelColumn cols[] = {
      {1, 12, hour12((uint8_t)h), nullptr, nullptr, false},
      {0, 59, s.alarmMinute(), nullptr, nullptr, true},
      {0, 1, (int16_t)(h >= 12), nullptr, AMPM, false},
    };
    self->_nav->openWheel("Alarm time", cols, 3, alPicked, self);
  } else {
    Nav::WheelColumn cols[] = {
      {0, 23, (int16_t)h, nullptr, nullptr, true},
      {0, 59, s.alarmMinute(), nullptr, nullptr, true},
    };
    self->_nav->openWheel("Alarm time", cols, 2, alPicked, self);
  }
}

// Saving a time turns the alarm on, as in mono.
void ClockScreen::alPicked(void* ctx, const int16_t* v) {
  ClockScreen* self = (ClockScreen*)ctx;
  AppServices* app = self->_app;
  int h = v[0];
  if (app != nullptr && app->timeFormat12h()) h = hour24((uint8_t)v[0], v[2] != 0);
  clockService().setAlarm((uint8_t)h, (uint8_t)v[1], true, app ? app->epochSeconds() : 0,
                          app ? app->tzOffsetMinutes() : 0);
}

void ClockScreen::alSwitched(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  bool on = lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED);
  AppServices* app = self->_app;
  s.setAlarm(s.alarmHour(), s.alarmMinute(), on, app ? app->epochSeconds() : 0, app ? app->tzOffsetMinutes() : 0);
  self->update();
}

void ClockScreen::alSound(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  openClockToneSheet(self->_nav, self->_sound, true, refreshed, self);
}

void ClockScreen::alVolume(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  openRingVolumeSheet(self->_nav, self->_sound, true, refreshed, self);
}

void ClockScreen::refreshed(void* ctx) {
  ClockScreen* self = (ClockScreen*)ctx;
  if (self->_screen != nullptr) self->update();
}

void ClockScreen::cityAdd(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  self->_nav->openCityPicker("Add city", cityAdded, cityPicked, self);
}

static const char* const CITY_ROWS[] = {"Remove city"};

void ClockScreen::cityClicked(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  self->_city = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  self->_nav->openSheet(CITY_ROWS, 1, cityAction, self);
}

void ClockScreen::cityAction(void* ctx, int row) {
  ClockScreen* self = (ClockScreen*)ctx;
  if (row != 0 || self->_city < 0 || self->_city >= clockService().cityCount()) return;
  clockService().removeCity(self->_city);
  self->_dirty = true;
}

bool ClockScreen::cityAdded(void* ctx, int city) {
  (void)ctx;
  ClockService& s = clockService();
  for (int i = 0; i < s.cityCount(); i++)
    if (s.cityAt(i) == city) return true;
  return false;
}

// Picking a city already on the list leaves the list as it is.
void ClockScreen::cityPicked(void* ctx, int city) {
  (void)ctx;
  clockService().addCity((uint8_t)city);
}

}  // namespace touch
}  // namespace mishmesh

#endif
