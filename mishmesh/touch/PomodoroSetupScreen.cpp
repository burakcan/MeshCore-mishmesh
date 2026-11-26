#ifdef MISHMESH_TOUCH_UI

#include "PomodoroSetupScreen.h"
#include "Ui.h"
#include <mishmesh/core/ClockText.h>

namespace mishmesh {
namespace touch {

lv_obj_t* PomodoroSetupScreen::build(Nav* nav) {
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Pomodoro", backClicked, this);
  _list = settingsList(scr);
  fill();
  return scr;
}

void PomodoroSetupScreen::fill() {
  lv_obj_clean(_list);
  for (int f = 0; f < POMO_FIELD_COUNT; f++) {
    lv_obj_t* r = settingsRow(_list, pomoField(f).label, fieldClicked, this, true);
    lv_obj_set_user_data(r, (void*)(intptr_t)f);
    char v[8];
    formatPomoField(v, sizeof(v), f);
    setText(rowValue(r), v);
  }
  switchRow(_list, "Auto-advance", clockService().pmAutoAdvance(), autoSwitched, this);
}

void PomodoroSetupScreen::fieldClicked(lv_event_t* e) {
  PomodoroSetupScreen* self = (PomodoroSetupScreen*)lv_event_get_user_data(e);
  int f = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  const PomoFieldDef& d = pomoField(f);
  self->_field = f;
  Nav::WheelColumn col = {d.min, d.max, pomoFieldValue(f), d.minutes ? "min" : nullptr, nullptr, false};
  self->_nav->openWheel(d.title, &col, 1, picked, self);
}

// This screen is rebuilt when the wheel closes, so it shows the new value.
void PomodoroSetupScreen::picked(void* ctx, const int16_t* v) {
  setPomoFieldValue(((PomodoroSetupScreen*)ctx)->_field, (uint8_t)v[0]);
}

void PomodoroSetupScreen::autoSwitched(lv_event_t* e) {
  clockService().setPmAutoAdvance(lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
}

void PomodoroSetupScreen::backClicked(lv_event_t* e) {
  ((PomodoroSetupScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
