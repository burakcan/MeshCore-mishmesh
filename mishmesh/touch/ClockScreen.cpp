#ifdef MISHMESH_TOUCH_UI

#include "ClockScreen.h"
#include "Ui.h"
#include <Arduino.h>
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const uint32_t TICK_MS = 50;

struct TabDef {
  const char* label;
  Icon icon;
};
static const TabDef TABS[] = {
  {"Stopwatch", Icon::Stopwatch}, {"Timer", Icon::Timer}, {"Pomodoro", Icon::Pomodoro},
  {"Alarm", Icon::Alarm}, {"World", Icon::Globe},
};

static bool touching() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
  return false;
}

// formatClock() writes "2:09 PM" in 12h mode.
void ClockTab::splitClock(const LocalTime& lt, char* digits, size_t cap, const char*& suffix) const {
  formatClock(digits, cap, lt, fmt12h());
  suffix = "";
  char* sp = strchr(digits, ' ');
  if (sp != nullptr) {
    *sp = '\0';
    suffix = lt.hour < 12 ? "AM" : "PM";
  }
}

lv_obj_t* ClockScreen::build(AppServices* app, sound::SoundEngine* sound, Nav* nav) {
  _app = app;
  _nav = nav;
  for (ClockTab* t : _pages) t->attach(app, sound, nav, this);
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);

  lv_obj_t* h = header(scr, "", backClicked, this);
  lv_obj_t* tabs = tabStrip(h);
  for (int i = 0; i < TAB_COUNT; i++) {
    _tabs[i] = tab(tabs, TABS[i].icon, TABS[i].label, tabClicked, this);
    lv_obj_set_user_data(_tabs[i], (void*)(intptr_t)i);
    setTabChecked(_tabs[i], i == _tab);
  }
  headerAction(h, Icon::Settings, settingsClicked, this);
  centerTab(_tabs[_tab], false);

  _body = box(scr);
  lv_obj_set_width(_body, LV_PCT(100));
  lv_obj_set_flex_grow(_body, 1);
  lv_obj_set_style_pad_hor(_body, theme::SIDE_PAD, 0);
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
  bool fmt12h = _app != nullptr && _app->timeFormat12h();
  return page().shape() | (fmt12h ? 1u << 4 : 0) | (portrait() ? 1u << 5 : 0);
}

// A turn arrives inside LVGL's layout pass, where sizes cannot be measured yet.
void ClockScreen::centerLater(void* self) {
  ClockScreen* c = (ClockScreen*)self;
  if (c->_screen != nullptr) centerTab(c->_tabs[c->_tab], false);
}

void ClockScreen::screenTurned(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e) && turned(e)) lv_async_call(centerLater, self);
}

void ClockScreen::fill() {
  lv_obj_clean(_body);
  page().build(_body);
  _shape = shape();
  _dirty = false;
  page().update(millis());
}

void ClockScreen::refresh() {
  if (_screen != nullptr) page().update(millis());
}

void ClockScreen::tabClicked(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  int t = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (t == self->_tab) return;
  setTabChecked(self->_tabs[self->_tab], false);
  setTabChecked(self->_tabs[t], true);
  centerTab(self->_tabs[t], true);
  self->_tab = (uint8_t)t;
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
  else self->refresh();
}

void ClockScreen::deleted(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

}  // namespace touch
}  // namespace mishmesh

#endif
