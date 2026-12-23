#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "ClockTabs.h"

namespace mishmesh {
namespace touch {

// The Clock app: its tabs in the header, Time & date settings behind the
// gear. ClockService keeps time and keeps counting with the screen closed;
// this only shows it. The body is rebuilt when its layout changes (a timer
// starts, a city is added) and otherwise updated in place from a short timer.
class ClockScreen : private ClockTab::Host {
public:
  lv_obj_t* build(AppServices* app, sound::SoundEngine* sound, Nav* nav);
  // Opening the app from the launcher starts on the first tab, as mono does;
  // coming back from a picker keeps the tab.
  void resetTab() { _tab = 0; }

  // The same rules as the mono ClockApplet: a running stopwatch holds the
  // screen on; a timer or Pomodoro in progress keeps the screen across a wake.
  bool blocksSleep() const { return &page() == &_stopwatch && _stopwatch.busy(); }
  bool keepOnWake() const { return page().busy(); }

private:
  static const int TAB_COUNT = 5;

  StopwatchTab _stopwatch;
  TimerTab _timer;
  PomodoroTab _pomodoro;
  AlarmTab _alarm;
  WorldTab _world;
  ClockTab* const _pages[TAB_COUNT] = {&_stopwatch, &_timer, &_pomodoro, &_alarm, &_world};

  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _tabs[TAB_COUNT] = {};
  lv_obj_t* _body = nullptr;
  lv_timer_t* _tick = nullptr;
  uint8_t _tab = 0;
  uint32_t _shape = 0;   // what the body was built for; see shape()
  bool _dirty = false;

  ClockTab& page() const { return *_pages[_tab]; }
  uint32_t shape() const;
  void fill();
  void fitTabs();
  void refresh() override;
  void rebuild() override { _dirty = true; }

  static void screenTurned(lv_event_t* e);
  static void fitLater(void* self);
  static void tabClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
