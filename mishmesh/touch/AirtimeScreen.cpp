#ifdef MISHMESH_TOUCH_UI

#include "AirtimeScreen.h"
#include <stdio.h>
#include <mishmesh/core/AirtimeHistory.h>
#include <mishmesh/core/Duration.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int RING = 84;
static const int SIDE_MIN_W = 170;   // in portrait it wraps below the ring
static const int CHART_MIN_H = 48;

static void legend(lv_obj_t* parent, const char* text, bool calm) {
  lv_obj_t* dot = fillPill(parent, calm);
  lv_obj_set_size(dot, 8, 8);
  label(parent, Type::Caption, Token::TextDim, text);
}

lv_obj_t* AirtimeScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  lv_obj_t* scr = open(nav, "Airtime");
  AirtimeStats st;
  if (app == nullptr || !app->airtimeStats(st)) {
    emptyState(scr, theme::Icon::Activity, "No airtime data");
    return scr;
  }
  lv_obj_t* body = settingsList(scr);
  lv_obj_set_style_pad_top(body, theme::space(3), 0);
  lv_obj_set_style_pad_row(body, theme::space(2), 0);

  lv_obj_t* top = box(body);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(top, theme::space(6), 0);
  _ring = ring(top, RING);
  lv_obj_t* mid = box(_ring);
  lv_obj_set_size(mid, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(mid, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_center(mid);
  _percent = label(mid, Type::Title, Token::Text, "");
  label(mid, Type::Caption, Token::TextDim, "TX free");

  lv_obj_t* stats = box(top);
  lv_obj_set_height(stats, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(stats, 1);
  lv_obj_set_style_min_width(stats, SIDE_MIN_W, 0);
  lv_obj_set_flex_flow(stats, LV_FLEX_FLOW_COLUMN);
  static const char* const LABELS[STAT_COUNT] = {"Sent", "Received", "Sent, 1 h", "Packets"};
  for (int i = 0; i < STAT_COUNT; i++) _values[i] = infoRow(stats, LABELS[i], "");

  if (st.history != nullptr) {
    lv_obj_t* key = box(body);
    lv_obj_set_size(key, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(key, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(key, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(key, theme::space(2), 0);
    legend(key, "Sent", false);
    legend(key, "Received", true);
    lv_obj_t* span = label(key, Type::Caption, Token::TextDim, "Last hour");
    lv_obj_set_flex_grow(span, 1);
    lv_obj_set_style_text_align(span, LV_TEXT_ALIGN_RIGHT, 0);
    _chart = barChart(body, &_bars);
    lv_obj_set_width(_chart, LV_PCT(100));
    lv_obj_set_style_min_height(_chart, CHART_MIN_H, 0);
    lv_obj_set_flex_grow(_chart, 1);
  } else {
    _chart = nullptr;
  }
  tick();
  watch(1000);
  return scr;
}

void AirtimeScreen::tick() {
  AirtimeStats st;
  if (!_app->airtimeStats(st)) return;
  uint32_t permille = st.txBudgetMax ? (uint32_t)((uint64_t)st.txBudgetMs * 1000 / st.txBudgetMax) : 0;
  if (permille > 1000) permille = 1000;
  setRing(_ring, (int)permille, false);
  char buf[32];
  snprintf(buf, sizeof(buf), "%u%%", (unsigned)(permille / 10));
  setText(_percent, buf);
  formatDuration(buf, sizeof(buf), st.txTotalMs / 1000);
  setText(_values[Sent], buf);
  formatDuration(buf, sizeof(buf), st.rxTotalMs / 1000);
  setText(_values[Received], buf);
  formatDuration(buf, sizeof(buf), st.history ? st.history->txWindowMs() / 1000 : 0);
  setText(_values[LastHour], buf);
  snprintf(buf, sizeof(buf), "%u out, %u in", (unsigned)(st.sentFlood + st.sentDirect),
           (unsigned)(st.recvFlood + st.recvDirect));
  setText(_values[Packets], buf);
  if (_chart == nullptr || st.history == nullptr) return;

  bool moved = false;
  _bars.count = st.history->bucketCount() < BarSeries::MAX ? st.history->bucketCount() : BarSeries::MAX;
  for (int i = 0; i < _bars.count; i++) {
    uint16_t tx = st.history->txBucket(i), rx = st.history->rxBucket(i);
    moved |= tx != _bars.lower[i] || rx != _bars.upper[i];
    _bars.lower[i] = tx;
    _bars.upper[i] = rx;
  }
  // What one minute may use if the whole budget is spread evenly.
  _bars.limit = st.txBudgetMax / (uint32_t)_bars.count;
  _bars.scale = st.history->maxBucket(true);
  if (_bars.limit > _bars.scale) _bars.scale = _bars.limit;
  if (moved) lv_obj_invalidate(_chart);
}

}  // namespace touch
}  // namespace mishmesh

#endif
