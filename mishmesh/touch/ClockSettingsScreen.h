#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/TimeFormat.h>
#include <lvgl.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

namespace touch {

// Sheets for a ring's tune and volume; both play the ring on pick. after runs
// once the choice is stored so the caller can show it.
void openClockToneSheet(Nav* nav, sound::SoundEngine* snd, bool alarm, void (*after)(void*), void* ctx);
void openRingVolumeSheet(Nav* nav, sound::SoundEngine* snd, bool alarm, void (*after)(void*), void* ctx);

// The mono Time & date settings: zone, formats, ring tunes and volumes, and
// the clock itself when it is not set automatically.
class ClockSettingsScreen {
public:
  lv_obj_t* build(AppServices* app, sound::SoundEngine* snd, Nav* nav);

private:
  AppServices* _app = nullptr;
  sound::SoundEngine* _sound = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _list = nullptr;
  char _dateRows[(int)DateFormat::COUNT][24];

  void fill();

  static void zoneClicked(lv_event_t* e);
  static bool zoneMarked(void* ctx, int city);
  static void zonePicked(void* ctx, int city);
  static void timeFmtClicked(lv_event_t* e);
  static void timeFmtPicked(void* ctx, int row);
  static void dateFmtClicked(lv_event_t* e);
  static void dateFmtPicked(void* ctx, int row);
  static void soundClicked(lv_event_t* e);
  static void volumeClicked(lv_event_t* e);
  static void autoSwitched(lv_event_t* e);
  static void setTimeClicked(lv_event_t* e);
  static void timePicked(void* ctx, const int16_t* v);
  static void refreshed(void* ctx);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
