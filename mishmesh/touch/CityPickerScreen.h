#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "VirtualList.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Every WorldClock city with its UTC offset, for the world clock's Add city
// and for the time zone.
class CityPickerScreen : private VirtualList::Source {
public:
  lv_obj_t* build(Nav* nav, const char* title, Nav::CityMarkFn marked, Nav::CityFn pick, void* ctx);

private:
  Nav* _nav = nullptr;
  Nav::CityMarkFn _marked = nullptr;
  Nav::CityFn _pick = nullptr;
  void* _ctx = nullptr;
  VirtualList _list;

  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  void rowClicked(int index) override;

  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
