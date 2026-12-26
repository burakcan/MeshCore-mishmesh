#ifdef MISHMESH_TOUCH_UI

#include "ClockSettingsScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <mishmesh/core/ClockRinger.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int MAX_TONES = 16;
static const int16_t YEAR_MIN = 2024, YEAR_MAX = 2099;

// One sheet is open at a time, so one set of pick state serves both.
static struct {
  sound::SoundEngine* snd;
  bool alarm;
  void (*after)(void*);
  void* ctx;
} s_ring;

static void tonePicked(void*, int row) {
  if (s_ring.alarm) clockService().setAlarmToneIdx((uint8_t)row);
  else clockService().setTimerToneIdx((uint8_t)row);
  playClockRing(s_ring.snd, s_ring.alarm);
  if (s_ring.after != nullptr) s_ring.after(s_ring.ctx);
}

static void volumePicked(void*, int row) {
  if (s_ring.alarm) clockService().setAlarmVolume((uint8_t)row);
  else clockService().setTimerVolume((uint8_t)row);
  playClockRing(s_ring.snd, s_ring.alarm);
  if (s_ring.after != nullptr) s_ring.after(s_ring.ctx);
}

void openClockToneSheet(Nav* nav, sound::SoundEngine* snd, bool alarm, void (*after)(void*), void* ctx) {
  s_ring = {snd, alarm, after, ctx};
  static const char* rows[MAX_TONES];
  int n = sound::clockToneCount();
  if (n > MAX_TONES) n = MAX_TONES;
  for (int i = 0; i < n; i++) rows[i] = sound::clockToneName(i);
  ClockService& cs = clockService();
  nav->openSheet(rows, n, tonePicked, nullptr, alarm ? cs.alarmToneIdx() : cs.timerToneIdx());
}

void openRingVolumeSheet(Nav* nav, sound::SoundEngine* snd, bool alarm, void (*after)(void*), void* ctx) {
  s_ring = {snd, alarm, after, ctx};
  static const char* const ROWS[] = {"System", "Low", "Mid", "High"};
  ClockService& cs = clockService();
  nav->openSheet(ROWS, 4, volumePicked, nullptr, alarm ? cs.alarmVolume() : cs.timerVolume());
}

// Kinds of row, kept in the row's user data.
enum Row : int { ZONE, TIME_FMT, DATE_FMT, ALARM_SOUND, ALARM_VOLUME, TIMER_SOUND, TIMER_VOLUME, SET_TIME };

lv_obj_t* ClockSettingsScreen::build(AppServices* app, sound::SoundEngine* snd, Nav* nav) {
  _app = app;
  _sound = snd;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Time & date", backClicked, this);
  _list = settingsList(scr);
  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  fill();
  return scr;
}

static LocalTime nowLocal(AppServices* app) {
  uint32_t now = app->epochSeconds();
  if (now != 0) return applyTz(now, app->tzOffsetMinutes());
  // Clock unset: a day past 12 so D/M and M/D read apart.
  LocalTime lt{};
  lt.year = 2026;
  lt.month = 12;
  lt.day = 31;
  lt.hour = 12;
  return lt;
}

void ClockSettingsScreen::fill() {
  if (_app == nullptr) return;
  lv_obj_clean(_list);
  ClockService& cs = clockService();
  char buf[24];

  lv_obj_t* r = settingsRow(_list, "Time zone", zoneClicked, this, true);
  int ci = _app->tzCityIndex();
  if (ci >= 0 && ci < worldCityCount()) {
    setText(rowValue(r), worldCity(ci).name);
  } else {
    formatOffset(buf, sizeof(buf), _app->tzOffsetMinutes());
    setText(rowValue(r), buf);
  }
  r = settingsRow(_list, "Time format", timeFmtClicked, this, true);
  setText(rowValue(r), _app->timeFormat12h() ? "12h" : "24h");
  r = settingsRow(_list, "Date format", dateFmtClicked, this, true);
  formatDate(buf, sizeof(buf), nowLocal(_app), (DateFormat)_app->dateFormat());
  setText(rowValue(r), buf);

  groupGap(_list);
  struct {
    const char* text;
    bool alarm, volume;
  } rings[] = {
    {"Alarm sound", true, false}, {"Alarm volume", true, true},
    {"Timer sound", false, false}, {"Timer volume", false, true},
  };
  for (auto& g : rings) {
    r = settingsRow(_list, g.text, g.volume ? volumeClicked : soundClicked, this, true);
    lv_obj_set_user_data(r, (void*)(intptr_t)g.alarm);
    uint8_t v = g.volume ? (g.alarm ? cs.alarmVolume() : cs.timerVolume())
                         : (g.alarm ? cs.alarmToneIdx() : cs.timerToneIdx());
    setText(rowValue(r), g.volume ? ringVolumeName(v) : sound::clockToneName(v));
  }

  groupGap(_list);
  switchRow(_list, "Set automatically", _app->autoTimeSync(), autoSwitched, this);
  if (!_app->autoTimeSync()) {
    r = settingsRow(_list, "Set date & time", setTimeClicked, this, true);
    formatDate(buf, sizeof(buf), nowLocal(_app), (DateFormat)_app->dateFormat());
    setText(rowValue(r), buf);
  }
}

void ClockSettingsScreen::zoneClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  self->_nav->openCityPicker("Time zone", zoneMarked, zonePicked, self);
}

bool ClockSettingsScreen::zoneMarked(void* ctx, int city) {
  return ((ClockSettingsScreen*)ctx)->_app->tzCityIndex() == city;
}

void ClockSettingsScreen::zonePicked(void* ctx, int city) { ((ClockSettingsScreen*)ctx)->_app->setTzCity(city); }

void ClockSettingsScreen::timeFmtClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  static const char* const ROWS[] = {"24h", "12h"};
  self->_nav->openSheet(ROWS, 2, timeFmtPicked, self, self->_app->timeFormat12h() ? 1 : 0);
}

void ClockSettingsScreen::timeFmtPicked(void* ctx, int row) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)ctx;
  self->_app->setTimeFormat12h(row == 1);
  refreshed(self);
}

// Each format is shown as today's date written in it.
void ClockSettingsScreen::dateFmtClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  LocalTime lt = nowLocal(self->_app);
  const int n = (int)DateFormat::COUNT;
  const char* rows[n];
  for (int i = 0; i < n; i++) {
    formatDate(self->_dateRows[i], sizeof(self->_dateRows[i]), lt, (DateFormat)i);
    rows[i] = self->_dateRows[i];
  }
  self->_nav->openSheet(rows, n, dateFmtPicked, self, self->_app->dateFormat());
}

void ClockSettingsScreen::dateFmtPicked(void* ctx, int row) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)ctx;
  self->_app->setDateFormat((uint8_t)row);
  refreshed(self);
}

void ClockSettingsScreen::soundClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  bool alarm = (bool)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  openClockToneSheet(self->_nav, self->_sound, alarm, refreshed, self);
}

void ClockSettingsScreen::volumeClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  bool alarm = (bool)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  openRingVolumeSheet(self->_nav, self->_sound, alarm, refreshed, self);
}

// The row under it comes and goes with the switch; rebuilt on the next frame
// so the switch is not deleted inside its own event.
void ClockSettingsScreen::autoSwitched(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  self->_app->setAutoTimeSync(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
  lv_async_call(refreshed, self);
}

void ClockSettingsScreen::setTimeClicked(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  LocalTime lt = nowLocal(self->_app);
  int16_t year = lt.year < YEAR_MIN ? YEAR_MIN : lt.year > YEAR_MAX ? YEAR_MAX : lt.year;
  Nav::WheelColumn cols[] = {
    {1, 31, lt.day, nullptr, nullptr, false},
    {1, 12, lt.month, nullptr, MONTHS, false},
    {YEAR_MIN, YEAR_MAX, year, nullptr, nullptr, false},
    {0, 23, lt.hour, nullptr, nullptr, true},
    {0, 59, lt.minute, nullptr, nullptr, true},
  };
  self->_nav->openWheel("Set date & time", cols, 5, timePicked, self);
}

void ClockSettingsScreen::timePicked(void* ctx, const int16_t* v) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)ctx;
  LocalTime lt{};
  lt.year = v[2];
  lt.month = (uint8_t)v[1];
  uint8_t dim = daysInMonth(lt.year, lt.month);
  lt.day = (uint8_t)(v[0] > dim ? dim : v[0]);
  lt.hour = (uint8_t)v[3];
  lt.minute = (uint8_t)v[4];
  self->_app->setEpochSeconds(composeUtc(lt, self->_app->tzOffsetMinutes()));
}

void ClockSettingsScreen::refreshed(void* ctx) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)ctx;
  if (self->_screen != nullptr) self->fill();
}

void ClockSettingsScreen::deleted(lv_event_t* e) {
  ClockSettingsScreen* self = (ClockSettingsScreen*)lv_event_get_user_data(e);
  if (self->_screen == lv_event_get_target(e)) self->_screen = nullptr;
}

void ClockSettingsScreen::backClicked(lv_event_t* e) {
  ((ClockSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
