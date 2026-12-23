#ifdef MISHMESH_TOUCH_UI

#include "ClockTabs.h"
#include "Ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mishmesh/core/ClockText.h>
#include <mishmesh/core/WorldClock.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

// Children of a world clock card, in the order buildCity() creates them.
enum { CITY_TOP, CITY_TIME, CITY_CAPTION };
enum { TOP_NAME, TOP_ICON };
enum { TIME_DIGITS, TIME_SUFFIX };

static const char* const CITY_ROWS[] = {"Remove city"};

// A city card on one row: name over caption on the left, the time on the
// right across both. The children keep buildCity()'s order.
static void wideCard(lv_obj_t* c) {
  static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
  static const int32_t ROWS[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
  lv_obj_set_grid_dsc_array(c, COLS, ROWS);
  lv_obj_set_grid_align(c, LV_GRID_ALIGN_STRETCH, LV_GRID_ALIGN_SPACE_EVENLY);
  lv_obj_set_style_pad_column(c, theme::space(3), 0);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_TOP), LV_GRID_ALIGN_STRETCH, 0, 1, LV_GRID_ALIGN_CENTER, 0, 1);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_TIME), LV_GRID_ALIGN_END, 1, 1, LV_GRID_ALIGN_CENTER, 0, 2);
  lv_obj_set_grid_cell(lv_obj_get_child(c, CITY_CAPTION), LV_GRID_ALIGN_START, 0, 1, LV_GRID_ALIGN_CENTER, 1, 1);
}

void WorldTab::build(lv_obj_t* body) {
  memset(_cities, 0, sizeof(_cities));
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
  lv_obj_t* grid = box(body);
  lv_obj_set_size(grid, LV_PCT(100), LV_PCT(100));
  lv_obj_set_style_pad_row(grid, theme::space(3), 0);
  lv_obj_set_style_pad_column(grid, theme::space(3), 0);
  lv_obj_set_grid_dsc_array(grid, tall ? TALL_COLS : COLS, tall ? TALL_ROWS : ROWS);
  int n = s.cityCount();
  for (int i = 0; i < n; i++) {
    _cities[i] = buildCity(grid, i, tall);
    lv_obj_set_grid_cell(_cities[i], LV_GRID_ALIGN_STRETCH, i % cols, 1, LV_GRID_ALIGN_STRETCH, i / cols, 1);
  }
  if (n < ClockService::MAX_CITIES) {
    lv_obj_t* add = tappableCard(grid, addClicked, this);
    lv_obj_set_grid_cell(add, LV_GRID_ALIGN_STRETCH, n % cols, 1, LV_GRID_ALIGN_STRETCH, n / cols, 1);
    lv_obj_set_flex_flow(add, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(add, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(add, theme::space(1), 0);
    setCardInset(add, true);
    iconLabel(add, Icon::Plus, 18, Token::TextDim);
    label(add, Type::Small, Token::TextDim, "Add city");
  }
}

lv_obj_t* WorldTab::buildCity(lv_obj_t* grid, int i, bool tall) {
  lv_obj_t* c = tappableCard(grid, cityClicked, this);
  lv_obj_set_user_data(c, (void*)(intptr_t)i);
  lv_obj_set_style_pad_hor(c, theme::space(tall ? 4 : 5), 0);
  lv_obj_set_style_pad_ver(c, theme::space(3), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_t* top = box(c);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* name = label(top, Type::BodyStrong, Token::Text, worldCity(clockService().cityAt(i)).name);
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
  return c;
}

void WorldTab::update(uint32_t) {
  ClockService& s = clockService();
  uint32_t epoch = _app != nullptr ? _app->epochSeconds() : 0;
  for (int i = 0; i < s.cityCount() && _cities[i] != nullptr; i++) updateCity(_cities[i], s.cityAt(i), epoch);
}

void WorldTab::updateCity(lv_obj_t* card, int city, uint32_t epoch) {
  lv_obj_t* time = lv_obj_get_child(card, CITY_TIME);
  lv_obj_t* caption = lv_obj_get_child(card, CITY_CAPTION);
  if (epoch == 0) {
    setText(lv_obj_get_child(time, TIME_DIGITS), "--:--");
    setText(lv_obj_get_child(time, TIME_SUFFIX), "");
    setText(caption, "");
    return;
  }
  int16_t off = worldCityOffsetNow(city, epoch);
  LocalTime lt = applyTz(epoch, off);
  char digits[12];
  const char* suffix;
  splitClock(lt, digits, sizeof(digits), suffix);
  setText(lv_obj_get_child(time, TIME_DIGITS), digits);
  setText(lv_obj_get_child(time, TIME_SUFFIX), suffix);

  bool night = lt.hour < 6 || lt.hour >= 18;
  bool wasNight = lv_obj_has_flag(card, LV_OBJ_FLAG_USER_1);
  if (night != wasNight) {
    setCardInset(card, night);
    lv_obj_set_flag(card, LV_OBJ_FLAG_USER_1, night);
  }
  setText(lv_obj_get_child(lv_obj_get_child(card, CITY_TOP), TOP_ICON), theme::icon(night ? Icon::Moon : Icon::Sun));

  int16_t hereOff = _app->tzOffsetMinutes();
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

void WorldTab::addClicked(lv_event_t* e) {
  WorldTab* self = (WorldTab*)lv_event_get_user_data(e);
  self->_nav->openCityPicker("Add city", added, picked, self);
}

void WorldTab::cityClicked(lv_event_t* e) {
  WorldTab* self = (WorldTab*)lv_event_get_user_data(e);
  self->_city = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  self->_nav->openSheet(CITY_ROWS, 1, cityAction, self);
}

void WorldTab::cityAction(void* ctx, int row) {
  WorldTab* self = (WorldTab*)ctx;
  if (row != 0 || self->_city < 0 || self->_city >= clockService().cityCount()) return;
  clockService().removeCity(self->_city);
  self->_host->rebuild();
}

bool WorldTab::added(void* ctx, int city) {
  (void)ctx;
  ClockService& s = clockService();
  for (int i = 0; i < s.cityCount(); i++)
    if (s.cityAt(i) == city) return true;
  return false;
}

// Picking a city already on the list leaves the list as it is.
void WorldTab::picked(void* ctx, int city) {
  (void)ctx;
  clockService().addCity((uint8_t)city);
}

}  // namespace touch
}  // namespace mishmesh

#endif
