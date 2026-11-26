#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Keyboard.h"
#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/MsgTypes.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Writing a message: a text area over the keyboard. Unsent text is kept as a
// draft for the same chat until the device restarts.
class ComposeScreen {
public:
  lv_obj_t* build(MessagesService* messages, AppServices* app, AppletStorage* storage, Nav* nav,
                  const ConvoKey& key, const char* seed);

private:
  MessagesService* _svc = nullptr;
  Nav* _nav = nullptr;
  ConvoKey _key = {};
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _ta = nullptr;
  lv_obj_t* _counter = nullptr;
  int _limit = MAX_TEXT;
  Keyboard _keyboard;

  void send();
  void updateCounter();

  static void sendClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void edited(lv_event_t* e);
  static void deleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
