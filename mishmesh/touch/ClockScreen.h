#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ClockService.h>
#include <lvgl.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

namespace touch {

// The Clock app: Stopwatch / Timer / Pomodoro / Alarm / World tabs in the
// header, Time & date settings behind the gear. ClockService keeps time and
// keeps counting with the screen closed; this only shows it. A tab is
// rebuilt when its layout changes (a timer starts, a city is added) and
// otherwise updated in place from a short timer.
class ClockScreen {
public:
  enum Tab : uint8_t { Stopwatch, Timer, Pomodoro, Alarm, World, TAB_COUNT };

  lv_obj_t* build(AppServices* app, sound::SoundEngine* sound, Nav* nav);
  // Opening the app from the launcher starts on the first tab, as mono does;
  // coming back from a picker keeps the tab.
  void resetTab() { _tab = Stopwatch; }

  // The same rules as the mono ClockApplet: a running stopwatch holds the
  // screen on; a timer or Pomodoro in progress keeps the screen across a wake.
  bool blocksSleep() const { return _tab == Stopwatch && clockService().swRunning(); }
  bool keepOnWake() const;

private:
  static const int MAX_LAP_ROWS = ClockService::MAX_LAPS;

  AppServices* _app = nullptr;
  sound::SoundEngine* _sound = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _tabs[TAB_COUNT] = {};
  lv_obj_t* _body = nullptr;
  lv_timer_t* _tick = nullptr;
  uint8_t _tab = Stopwatch;
  uint32_t _shape = 0;   // what the body was built for; see shape()
  bool _dirty = false;

  // What the current tab's update() writes to. Only the current tab's are set.
  lv_obj_t* _big = nullptr;
  lv_obj_t* _small = nullptr;
  lv_obj_t* _caption = nullptr;
  lv_obj_t* _primary = nullptr;
  lv_obj_t* _secondary = nullptr;
  lv_obj_t* _ring = nullptr;
  lv_obj_t* _phase = nullptr;
  lv_obj_t* _laps = nullptr;
  lv_obj_t* _dots = nullptr;
  lv_obj_t* _switch = nullptr;
  lv_obj_t* _chips[6] = {};
  lv_obj_t* _cities[ClockService::MAX_CITIES] = {};
  int _lapsShown = -1;
  int _city = -1;     // the city a sheet was opened for
  int _pmRow = -1;    // the Pomodoro setting a wheel was opened for

  uint32_t shape() const;
  void fill();
  void update();
  void buildStopwatch();
  void buildTimerIdle();
  void buildTimerRunning();
  void buildPomodoroIdle();
  void buildPomodoroRunning();
  void buildAlarm();
  void buildWorld();
  void updateStopwatch(uint32_t now);
  void updateLaps();
  void updateTimer(uint32_t now);
  void updatePomodoro(uint32_t now);
  void updateAlarm();
  void updateWorld();
  lv_obj_t* buildRing(lv_obj_t* parent);
  lv_obj_t* ringRow();
  lv_obj_t* sideColumn(lv_obj_t* parent);
  void ringActions(lv_obj_t* side, lv_event_cb_t toggle, lv_event_cb_t reset);
  void wideCard(lv_obj_t* card);
  void fitTabs();

  static void screenTurned(lv_event_t* e);
  static void tabClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);

  static void swPrimary(lv_event_t* e);
  static void swSecondary(lv_event_t* e);
  static void tmToggle(lv_event_t* e);
  static void tmReset(lv_event_t* e);
  static void tmEdit(lv_event_t* e);
  static void tmPreset(lv_event_t* e);
  static void tmPicked(void* ctx, const int16_t* v);
  static void pmToggle(lv_event_t* e);
  static void pmReset(lv_event_t* e);
  static void pmTile(lv_event_t* e);
  static void pmPicked(void* ctx, const int16_t* v);
  static void pmAuto(lv_event_t* e);
  static void alEdit(lv_event_t* e);
  static void alPicked(void* ctx, const int16_t* v);
  static void alSwitched(lv_event_t* e);
  static void alSound(lv_event_t* e);
  static void alVolume(lv_event_t* e);
  static void refreshed(void* ctx);
  static void cityAdd(lv_event_t* e);
  static void cityClicked(lv_event_t* e);
  static void cityAction(void* ctx, int row);
  static void pmAutoCard(lv_event_t* e);
  static bool cityAdded(void* ctx, int city);
  static void cityPicked(void* ctx, int city);
};

}  // namespace touch
}  // namespace mishmesh

#endif
