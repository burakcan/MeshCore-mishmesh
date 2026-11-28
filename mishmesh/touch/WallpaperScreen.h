#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>
#include <mishmesh/core/WallpaperArt.h>

namespace mishmesh {
namespace touch {

// Settings > Display > Wallpaper: a thumbnail per preset, None, and Custom
// while this orientation has an uploaded picture. A tap applies and saves it.
// Below, the way to upload a picture, which needs a readable SD card.
class WallpaperScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _thumbs[WALLPAPER_CHOICES] = {};
  lv_obj_t* _upload = nullptr;
  lv_timer_t* _tick = nullptr;
  uint8_t _card = 0;   // SdState the row and Custom were last shown for
  // LVGL keeps the pointer: the row template has to outlive the grid.
  int32_t _rows[(WALLPAPER_CHOICES + 2) / 3 + 1];

  void arrange(lv_obj_t* grid);
  void refresh();
  void mark();
  void showCard();
  static void thumbClicked(lv_event_t* e);
  static void uploadClicked(lv_event_t* e);
  static void resized(lv_event_t* e);
  static void refreshLater(void* self);
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
