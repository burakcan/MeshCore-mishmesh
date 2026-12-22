#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "PullSheet.h"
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
class Drawer : private PullSheet::Host {
public:
  struct Host {
    virtual ~Host() {}
    // Open: the scrim joins the Back key group; closed: it has left.
    virtual void drawerOpened(lv_obj_t* scrim) = 0;
    virtual void drawerClosed() = 0;
    // On every move; offset 0 is shut.
    virtual void drawerMoved(int32_t offset) = 0;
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
  bool dragged() const { return _sheet.dragged(); }
  // Fades the status bar's hint by how far another sheet (the app drawer) is
  // out.
  void coverHint(int32_t offset, int32_t height);
#ifdef MISHMESH_FRAME_PROFILE
  void open() { _sheet.open(); }
#endif

private:
  AppServices* _app = nullptr;
  sound::SoundEngine* _snd = nullptr;
  Host* _host = nullptr;
  PullSheet _sheet;
  lv_obj_t* _hint = nullptr;
  lv_opa_t _hintOwn = LV_OPA_COVER;     // faded by this drawer coming out
  lv_opa_t _hintCover = LV_OPA_COVER;   // and by the app drawer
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
  bool _shown = false;

  QuickTile _tiles[QUICK_TILE_COUNT];
  lv_obj_t* _tile[QUICK_TILE_COUNT];
  int _count = 0;
  int _flashTile = -1;          // a caption showing an action's result
  uint32_t _flashUntil = 0;

  void buildPanel();
  void fillPanel();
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
  void activate(int i, bool longPress);
  void showHint();
  void sheetOpened(PullSheet* s, lv_obj_t* scrim) override;
  void sheetClosed(PullSheet* s) override;

  static void moved(void* ctx, int32_t offset, int32_t height);
  static void tileShort(lv_event_t* e);
  static void tileLong(lv_event_t* e);
  static void tick(lv_timer_t* t);
  static void volumeChanged(lv_event_t* e);
  static void brightnessChanged(lv_event_t* e);
  static void muteClicked(lv_event_t* e);
  static void layerResized(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
