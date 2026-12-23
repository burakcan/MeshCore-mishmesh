#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/TimeFormat.h>
#include <lvgl.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

namespace touch {

// One tab of the Clock app. build() fills an empty body, update() keeps it
// current from the screen's timer.
class ClockTab {
public:
  struct Host {
    virtual ~Host() {}
    // Update now rather than on the next tick.
    virtual void refresh() = 0;
    // Build again on the next tick, not inside the click that asked for it.
    virtual void rebuild() = 0;
  };

  virtual ~ClockTab() {}
  void attach(AppServices* app, sound::SoundEngine* snd, Nav* nav, Host* host) {
    _app = app;
    _sound = snd;
    _nav = nav;
    _host = host;
  }
  virtual void build(lv_obj_t* body) = 0;
  virtual void update(uint32_t now) = 0;
  // The tab is built again when this changes. Under 16.
  virtual uint32_t shape() const { return 0; }
  // Something is counting: the screen is still there after a wake.
  virtual bool busy() const { return false; }

protected:
  AppServices* _app = nullptr;
  sound::SoundEngine* _sound = nullptr;
  Nav* _nav = nullptr;
  Host* _host = nullptr;

  bool fmt12h() const { return _app != nullptr && _app->timeFormat12h(); }
  // The digit fonts have no letters, so AM or PM goes in a label of its own.
  void splitClock(const LocalTime& lt, char* digits, size_t cap, const char*& suffix) const;
};

class StopwatchTab : public ClockTab {
public:
  void build(lv_obj_t* body) override;
  void update(uint32_t now) override;
  bool busy() const override { return clockService().swRunning(); }

private:
  lv_obj_t* _big = nullptr;
  lv_obj_t* _tenths = nullptr;
  lv_obj_t* _lap = nullptr;
  lv_obj_t* _primary = nullptr;
  lv_obj_t* _secondary = nullptr;
  lv_obj_t* _laps = nullptr;
  int _lapsShown = -1;

  void buildLaps(lv_obj_t* parent);
  void updateLaps();
  static void toggle(lv_event_t* e);
  static void lapOrReset(lv_event_t* e);
};

class TimerTab : public ClockTab {
public:
  void build(lv_obj_t* body) override;
  void update(uint32_t now) override;
  uint32_t shape() const override { return busy() ? 1 : 0; }
  bool busy() const override { return clockService().tmRunning() || clockService().tmPaused(); }

private:
  static const int PRESETS = 6;

  lv_obj_t* _big = nullptr;
  lv_obj_t* _chips[PRESETS] = {};
  // Only while it runs.
  lv_obj_t* _ring = nullptr;
  lv_obj_t* _caption = nullptr;
  lv_obj_t* _ringsAt = nullptr;
  lv_obj_t* _primary = nullptr;

  void buildIdle(lv_obj_t* body);
  void buildRunning(lv_obj_t* body);
  void buildActions(lv_obj_t* side);
  void updateRunning(uint32_t now);
  static void toggle(lv_event_t* e);
  static void reset(lv_event_t* e);
  static void edit(lv_event_t* e);
  static void preset(lv_event_t* e);
  static void picked(void* ctx, const int16_t* v);
};

class PomodoroTab : public ClockTab {
public:
  void build(lv_obj_t* body) override;
  void update(uint32_t now) override;
  uint32_t shape() const override { return busy() ? 1 : 0; }
  bool busy() const override { return clockService().pmActive(); }

private:
  lv_obj_t* _panel = nullptr;
  lv_obj_t* _phase = nullptr;
  lv_obj_t* _blocks = nullptr;
  lv_obj_t* _big = nullptr;
  lv_obj_t* _caption = nullptr;
  lv_obj_t* _timeline = nullptr;
  lv_obj_t* _primary = nullptr;
  lv_obj_t* _secondary = nullptr;

  void buildReadout();
  void buildTimeline();
  void buildActions();
  void updateTimeline(int current, int pct);
  static void toggle(lv_event_t* e);
  static void setupOrReset(lv_event_t* e);
};

class AlarmTab : public ClockTab {
public:
  void build(lv_obj_t* body) override;
  void update(uint32_t now) override;

private:
  lv_obj_t* _big = nullptr;
  lv_obj_t* _suffix = nullptr;
  lv_obj_t* _caption = nullptr;
  lv_obj_t* _switch = nullptr;
  lv_obj_t* _soundRow = nullptr;
  lv_obj_t* _volumeRow = nullptr;

  void set(int hour, int minute, bool on);
  static void edit(lv_event_t* e);
  static void picked(void* ctx, const int16_t* v);
  static void switched(lv_event_t* e);
  static void soundClicked(lv_event_t* e);
  static void volumeClicked(lv_event_t* e);
  static void changed(void* ctx);
};

class WorldTab : public ClockTab {
public:
  void build(lv_obj_t* body) override;
  void update(uint32_t now) override;
  uint32_t shape() const override { return clockService().cityCount(); }

private:
  lv_obj_t* _cities[ClockService::MAX_CITIES] = {};
  int _city = -1;   // the city a sheet was opened for

  lv_obj_t* buildCity(lv_obj_t* grid, int i, bool tall);
  void updateCity(lv_obj_t* card, int city, uint32_t epoch);
  static void addClicked(lv_event_t* e);
  static void cityClicked(lv_event_t* e);
  static void cityAction(void* ctx, int row);
  static bool added(void* ctx, int city);
  static void picked(void* ctx, int city);
};

}  // namespace touch
}  // namespace mishmesh

#endif
