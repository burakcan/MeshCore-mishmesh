#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Keyboard.h"
#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// One line of text to type (a region, a quick reply). Done hands the text to
// the caller, then closes.
class TextEntryScreen {
public:
  lv_obj_t* build(AppletStorage* storage, Nav* nav, const char* title, const char* initial, int maxBytes,
                  Nav::TextFn done, void* ctx, bool number);

private:
  Nav* _nav = nullptr;
  Nav::TextFn _done = nullptr;
  void* _ctx = nullptr;
  lv_obj_t* _ta = nullptr;
  Keyboard _keyboard;

  void finish();
  static void doneClicked(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
