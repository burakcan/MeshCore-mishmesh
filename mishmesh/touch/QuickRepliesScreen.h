#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The canned replies: add, edit, reorder and delete.
class QuickRepliesScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  Nav* _nav = nullptr;
  lv_obj_t* _list = nullptr;
  int _selected = -1;

  void fill();

  static void backClicked(lv_event_t* e);
  static void addClicked(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
  static void actionPicked(void* ctx, int row);
  static bool added(void* ctx, const char* text);
  static bool edited(void* ctx, const char* text);
  static void deleteConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
