#ifdef MISHMESH_TOUCH_UI

#include "DisplaySettingsScreen.h"
#include "Ui.h"
#include <mishmesh/core/UiPrefs.h>

namespace mishmesh {
namespace touch {

lv_obj_t* DisplaySettingsScreen::build(Nav* nav) {
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Display", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  switchRow(list, "Lock screen", uiPrefs().lockScreen(), lockToggled, this);
  return scr;
}

void DisplaySettingsScreen::lockToggled(lv_event_t* e) {
  uiPrefs().setLockScreen(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}

void DisplaySettingsScreen::backClicked(lv_event_t* e) {
  ((DisplaySettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
