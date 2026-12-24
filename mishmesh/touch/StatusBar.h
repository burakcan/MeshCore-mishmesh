#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The strip across the top: the node name on Home, which has the big clock,
// the time everywhere else, then the indicators and the battery.
class StatusBar {
public:
  void begin();
  lv_obj_t* root() const { return _root; }
  void show(bool shown);
  void showName(const char* name);
  void showTime();
  // onImage: the ink for text lying on the wallpaper. refit judges the text
  // against the picture again even if nothing else changed.
  void setInk(bool onImage, bool refit);
  // The handle that says the bar pulls down gives way to a sheet coming out.
  void fadeHint(lv_opa_t opa) { lv_obj_set_style_opa(_hint, opa, 0); }

private:
  lv_obj_t* _root = nullptr;
  lv_obj_t* _name = nullptr;
  lv_obj_t* _time = nullptr;
  lv_obj_t* _icons = nullptr;
  lv_obj_t* _battery = nullptr;
  lv_obj_t* _hint = nullptr;
  bool _onImage = false;

  void fillIndicators();
  void fitHint();
  static void resized(lv_event_t* e);
  static void indicatorsChanged(lv_observer_t* o, lv_subject_t* s);
};

}  // namespace touch
}  // namespace mishmesh

#endif
