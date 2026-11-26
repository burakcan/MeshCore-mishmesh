#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include <helpers/ui/DisplayDriver.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/QuickToggles.h>
#include <mishmesh/sound/SoundEngine.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The pull-down quick settings: Bluetooth and GPS pills, brightness and
// sound sliders with the theme and mute buttons beside them, and Advert. The
// panel follows the finger: drag down on the status bar (or anywhere on
// Home) to pull it, release past half way (or flick) and it snaps open; drag
// it up, tap below it or press Back to close. It is built once on the top
// layer, under the status bar, so it covers whatever screen is up.
class Drawer {
public:
  struct Host {
    virtual ~Host() {}
    // Open: the scrim joins the Back key group; closed: it has left.
    virtual void drawerOpened(lv_obj_t* scrim) = 0;
    virtual void drawerClosed() = 0;
    virtual void themeChanged() = 0;
    virtual void openWifi() = 0;
  };

  // statusBar is on the top layer already; it pulls the drawer and stays
  // drawn over the panel.
  void begin(lv_obj_t* statusBar, AppServices* app, sound::SoundEngine* snd, DisplayDriver* panel, Host* host);
  // A press anywhere on obj can pull the drawer too (Home). Its events go
  // with it.
  void pullFrom(lv_obj_t* obj);
  void closeNow();   // no animation: the screen is going off
#ifdef MISHMESH_FRAME_PROFILE
  void open() { snap(true); }
#endif

private:
  AppServices* _app = nullptr;
  sound::SoundEngine* _snd = nullptr;
  Host* _host = nullptr;
  lv_obj_t* _scrim = nullptr;
  lv_obj_t* _hint = nullptr;
  lv_obj_t* _panel = nullptr;
  // Pill rows. _middle only holds pills in portrait, _bottom only in
  // landscape. _filler stands in for a portrait pill's missing partner.
  lv_obj_t* _pills = nullptr;
  lv_obj_t* _middle = nullptr;
  lv_obj_t* _bottom = nullptr;
  lv_obj_t* _filler = nullptr;
  DisplayDriver* _display = nullptr;
  lv_obj_t* _volume = nullptr;
  lv_obj_t* _brightness = nullptr;
  lv_obj_t* _mute = nullptr;
  int _unmuted = 0;     // the level mute gives back
  bool _fine = false;   // the slider runs 0..100 (a speaker)
  lv_timer_t* _timer = nullptr;
  int32_t _height = 0;
  int32_t _y = 0;        // panel top; -_height is fully closed
  int32_t _target = 0;   // where the last snap was headed
  int32_t _pressY = 0;
  int32_t _pressPanelY = 0;
  bool _dragging = false;
  bool _dragged = false;     // this press became a pull
  bool _shown = false;
  bool _announced = false;   // the shell was told it opened

  QuickTile _tiles[QUICK_TILE_COUNT];
  lv_obj_t* _tile[QUICK_TILE_COUNT];
  int _count = 0;
  int _flashTile = -1;          // a caption showing an action's result
  uint32_t _flashUntil = 0;

  void pill(lv_obj_t* parent, QuickTile t);
  void round(lv_obj_t* parent, QuickTile t, theme::Icon icon);
  void roundLook(lv_obj_t* b);
  void track(lv_obj_t* b, QuickTile t);
  lv_obj_t* pillSlider(lv_obj_t* parent, theme::Icon icon, int32_t min, int32_t max, lv_event_cb_t onChange);
  int level() const;
  void apply(int v, bool save);
  void refresh();
  void arrange();
  void pillShape(lv_obj_t* b, QuickTile t, bool tall);
  void setY(int32_t y);
  void snap(bool open);
  void release();
  void activate(int i, bool longPress);

  static void dragEvent(lv_event_t* e);
  static void scrimClicked(lv_event_t* e);
  static void cancel(lv_event_t* e);
  static void tileShort(lv_event_t* e);
  static void tileLong(lv_event_t* e);
  static void tick(lv_timer_t* t);
  static void volumeChanged(lv_event_t* e);
  static void brightnessChanged(lv_event_t* e);
  static void muteClicked(lv_event_t* e);
  static void layerResized(lv_event_t* e);
  static void panelResized(lv_event_t* e);
  static void animY(void* panel, int32_t y);
  static void animDone(lv_anim_t* a);
};

}  // namespace touch
}  // namespace mishmesh

#endif
