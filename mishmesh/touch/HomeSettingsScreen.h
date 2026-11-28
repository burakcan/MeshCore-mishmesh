#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "AppCatalog.h"
#include "Nav.h"
#include <lvgl.h>
#include <mishmesh/core/UiPrefs.h>

namespace mishmesh {
namespace touch {

// Which apps the home screen's first three buttons open.
class HomeSettingsScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  Nav* _nav = nullptr;
  lv_obj_t* _values[UiPrefs::TOUCH_SHORTCUTS] = {};
  // Sheet row i maps to _apps[i]; row 0 is always "None".
  const char* _rows[UiPrefs::TOUCH_APP_COUNT + 1] = {};
  int _apps[UiPrefs::TOUCH_APP_COUNT + 1] = {};
  int _rowCount = 0;
  int _slot = 0;

  void setValue(int slot);
  static void rowClicked(lv_event_t* e);
  static void picked(void* ctx, int row);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
