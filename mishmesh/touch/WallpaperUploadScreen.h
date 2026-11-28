#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/net/Esp32WallpaperServer.h>

namespace mishmesh {

class WifiService;

namespace touch {

// Serves the upload page while it is up, with its address as text and a QR
// code; a finished upload switches the wallpaper to Custom. Without Wi-Fi or
// a readable card it says so instead. The server stops when the screen goes,
// when Wi-Fi drops, and from the panel going to sleep until it is unlocked.
class WallpaperUploadScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);
  // Holds the panel awake: the upload comes from another device.
  bool serving() const { return _server.running(); }
  bool receiving() const { return _server.upload().receiving(); }
  void pause() {
    _paused = true;
    _server.stop();
  }
  void resume() { _paused = false; }

private:
  enum class Mode : uint8_t { None, NoCard, BadCard, WifiOff, Joining, Failed, Serving };

  WifiService* _wifi = nullptr;
  SdCard* _sd = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _body = nullptr;
  lv_obj_t* _status = nullptr;
  lv_timer_t* _tick = nullptr;
  Mode _mode = Mode::None;
  bool _failed = false;
  bool _paused = false;
  uint32_t _seenSeq = 0;
  Esp32WallpaperServer _server;

  Mode wanted();
  void fill(Mode m);
  void fillServing();
  void message(const char* title, const char* body, bool wifiButton);
  void flow();
  void showStatus();

  static void tick(lv_timer_t* t);
  static void wifiClicked(lv_event_t* e);
  static void resized(lv_event_t* e);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
