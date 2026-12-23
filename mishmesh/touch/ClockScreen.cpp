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
  headerAction(h, Icon::Settings, settingsClicked, this);
  fitTabs();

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

// The checked tab shows its name when the strip has room for it; when it does
// not (Stopwatch at 320, anything at 240) every tab goes icon only and they
// share the strip, so none is pushed off the edge.
void ClockScreen::fitTabs() {
  lv_obj_t* strip = lv_obj_get_parent(_tabs[0]);
  for (int i = 0; i < TAB_COUNT; i++) {
    setTabCompact(_tabs[i], false);
    setTabChecked(_tabs[i], i == _tab);
  }
  lv_obj_update_layout(strip);
  int32_t need = lv_obj_get_style_pad_column(strip, LV_PART_MAIN) * (TAB_COUNT - 1);
  for (int i = 0; i < TAB_COUNT; i++) need += lv_obj_get_width(_tabs[i]);
  if (need <= lv_obj_get_content_width(strip)) return;
  for (int i = 0; i < TAB_COUNT; i++) {
    setTabCompact(_tabs[i], true);
    setTabChecked(_tabs[i], i == _tab);
  }
}

// A turn arrives inside LVGL's layout pass, where sizes cannot be measured yet.
void ClockScreen::fitLater(void* self) {
  ClockScreen* c = (ClockScreen*)self;
  if (c->_screen != nullptr) c->fitTabs();
}

void ClockScreen::screenTurned(lv_event_t* e) {
  ClockScreen* self = (ClockScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e) && turned(e)) lv_async_call(fitLater, self);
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
  self->_tab = (uint8_t)t;
  self->fitTabs();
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
