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

static void fmtMinutes(char* out, size_t cap, uint32_t mins) {
  if (mins >= 60 && mins % 60) snprintf(out, cap, "%uh %um", (unsigned)(mins / 60), (unsigned)(mins % 60));
  else if (mins >= 60) snprintf(out, cap, "%uh", (unsigned)(mins / 60));
  else snprintf(out, cap, "%um", (unsigned)mins);
}

// The whole tab is one panel in the phase's color: blue to focus, green to
// rest.
void PomodoroTab::build(lv_obj_t* body) {
  _panel = box(body);
  lv_obj_add_style(_panel, theme::style(theme::Style::PanelFocus), 0);
  lv_obj_add_style(_panel, theme::style(theme::Style::PanelRest), LV_STATE_USER_1);
  lv_obj_set_width(_panel, LV_PCT(100));
  lv_obj_set_flex_grow(_panel, 1);
  lv_obj_set_style_pad_hor(_panel, theme::space(5), 0);
  lv_obj_set_style_pad_ver(_panel, theme::space(4), 0);
  lv_obj_set_flex_flow(_panel, LV_FLEX_FLOW_COLUMN);
  buildReadout();
  buildTimeline();
  buildActions();
}

void PomodoroTab::buildReadout() {
  lv_obj_t* top = box(_panel);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  _phase = label(top, Type::Caption, Token::OnAccent, "");
  lv_obj_set_style_text_letter_space(_phase, 1, 0);
  _blocks = label(top, Type::Small, Token::OnAccent, "");
  lv_obj_set_style_text_opa(_blocks, LV_OPA_80, 0);

  lv_obj_t* mid = box(_panel);
  lv_obj_set_width(mid, LV_PCT(100));
  lv_obj_set_flex_grow(mid, 1);
  lv_obj_set_flex_flow(mid, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(mid, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  _big = label(mid, Type::Display, Token::OnAccent, "");
  _caption = label(mid, Type::Small, Token::OnAccent, "");
  lv_obj_set_style_text_opa(_caption, LV_OPA_80, 0);
}

// The set itself, each block and break as long as it lasts: focus, break,
// focus, ..., long break.
void PomodoroTab::buildTimeline() {
  ClockService& s = clockService();
  _timeline = box(_panel);
  lv_obj_set_size(_timeline, LV_PCT(100), 8);
  lv_obj_set_flex_flow(_timeline, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(_timeline, 3, 0);
  lv_obj_set_style_margin_bottom(_timeline, theme::space(4), 0);
  int n = s.pmSetCount();
  for (int b = 0; b < n; b++) {
    for (int k = 0; k < 2; k++) {
      int mins = k == 0 ? s.pmFocusMin() : b + 1 < n ? s.pmShortMin() : s.pmLongMin();
      lv_obj_t* seg = box(_timeline);
      lv_obj_add_style(seg, theme::style(theme::Style::PanelInk), 0);
      lv_obj_set_style_radius(seg, 4, 0);
      lv_obj_set_style_bg_opa(seg, LV_OPA_20, 0);
      lv_obj_set_height(seg, LV_PCT(100));
      lv_obj_set_flex_grow(seg, mins);
      lv_obj_t* fill = box(seg);
      lv_obj_add_style(fill, theme::style(theme::Style::PanelInk), 0);
      lv_obj_set_style_radius(fill, 4, 0);
      lv_obj_set_style_bg_opa(fill, LV_OPA_70, 0);
      lv_obj_set_size(fill, 0, LV_PCT(100));
    }
  }
}

void PomodoroTab::buildActions() {
  lv_obj_t* bottom = box(_panel);
  lv_obj_set_size(bottom, LV_PCT(100), theme::ROW_H);
  lv_obj_set_flex_flow(bottom, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(bottom, theme::space(3), 0);
  _secondary = button(bottom, setupOrReset, this);
  lv_obj_add_style(_secondary, theme::style(theme::Style::PanelInk), 0);
  lv_obj_set_style_bg_opa(_secondary, LV_OPA_20, 0);
  lv_obj_set_size(_secondary, theme::ROW_H, LV_PCT(100));
  lv_obj_center(iconLabel(_secondary, Icon::Sliders, 18, Token::OnAccent));
  _primary = button(bottom, toggle, this);
  lv_obj_add_style(_primary, theme::style(theme::Style::PanelInk), 0);
  lv_obj_set_height(_primary, LV_PCT(100));
  lv_obj_set_flex_grow(_primary, 1);
  lv_obj_set_flex_flow(_primary, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_primary, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(_primary, theme::space(2), 0);
  iconLabel(_primary, Icon::Play, 18, Token::Text);
  label(_primary, Type::BodyStrong, Token::Text, "Start");
}

void PomodoroTab::update(uint32_t now) {
  ClockService& s = clockService();
  bool active = s.pmActive();
  PomoPhase p = active ? s.pmPhase() : PomoPhase::Focus;
  bool rest = p == PomoPhase::ShortBreak || p == PomoPhase::LongBreak;
  if (rest) lv_obj_add_state(_panel, LV_STATE_USER_1);
  else lv_obj_remove_state(_panel, LV_STATE_USER_1);
  setText(_phase, pomoPhaseWord(p));

  int n = s.pmSetCount();
  int block = active ? s.pmBlock() : 0;
  uint8_t pct = active ? s.pmElapsedPct(now) : 0;
  char buf[32];
  if (active) {
    snprintf(buf, sizeof(buf), "Block %d of %d", block, n);
  } else {
    char total[16];
    fmtMinutes(total, sizeof(total), (uint32_t)n * s.pmFocusMin() + (uint32_t)(n - 1) * s.pmShortMin() + s.pmLongMin());
    snprintf(buf, sizeof(buf), "%d blocks, %s", n, total);
  }
  setText(_blocks, buf);

  if (active) formatCountdown(buf, sizeof(buf), s.pmRemainingMs(now));
  else formatDurationSecs(buf, sizeof(buf), (uint32_t)s.pmFocusMin() * 60u);
  setText(_big, buf);

  buf[0] = '\0';
  if (!active)
    snprintf(buf, sizeof(buf), "Then a %um %s", (unsigned)(n > 1 ? s.pmShortMin() : s.pmLongMin()),
             n > 1 ? "short break" : "long break");
  else if (p == PomoPhase::Focus && block < n)
    snprintf(buf, sizeof(buf), "Next: Short break %um", (unsigned)s.pmShortMin());
  else if (p == PomoPhase::Focus)
    snprintf(buf, sizeof(buf), "Next: Long break %um", (unsigned)s.pmLongMin());
  else if (p == PomoPhase::ShortBreak)
    snprintf(buf, sizeof(buf), "Next: Focus %um", (unsigned)s.pmFocusMin());
  setText(_caption, buf);

  int cur = -1;
  if (active) cur = p == PomoPhase::LongBreak ? 2 * n - 1 : 2 * (block - 1) + (rest ? 1 : 0);
  updateTimeline(cur, pct);

  setText(lv_obj_get_child(_secondary, 0), theme::icon(active ? Icon::Reset : Icon::Sliders));
  // Without auto-advance each phase waits, armed, for Start.
  if (s.pmRunning()) setAction(_primary, Icon::Pause, "Pause");
  else setAction(_primary, Icon::Play, !active || pct == 0 ? "Start" : "Resume");
}

// The segment in progress fills as it runs; those before it are full.
void PomodoroTab::updateTimeline(int current, int pct) {
  int segs = (int)lv_obj_get_child_count(_timeline);
  for (int i = 0; i < segs; i++) {
    int w = i < current ? 100 : i == current ? pct : 0;
    lv_obj_t* fill = lv_obj_get_child(lv_obj_get_child(_timeline, i), 0);
    if (lv_obj_get_style_width(fill, LV_PART_MAIN) != lv_pct(w)) lv_obj_set_width(fill, lv_pct(w));
  }
}

void PomodoroTab::toggle(lv_event_t* e) {
  PomodoroTab* self = (PomodoroTab*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  if (s.pmActive()) s.pmToggle(millis());
  else s.pmStart(millis());
  self->_host->refresh();
}

// Setup while idle; once a set is going it resets it.
void PomodoroTab::setupOrReset(lv_event_t* e) {
  PomodoroTab* self = (PomodoroTab*)lv_event_get_user_data(e);
  if (clockService().pmActive()) {
    clockService().pmReset();
    self->_host->refresh();
  } else {
    self->_nav->openPomodoroSetup();
  }
}

}  // namespace touch
}  // namespace mishmesh

#endif
