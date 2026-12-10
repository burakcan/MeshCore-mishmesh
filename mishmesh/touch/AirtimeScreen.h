#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include "Ui.h"
#include <mishmesh/core/Applet.h>

namespace mishmesh {
namespace touch {

// How much of the duty-cycle budget is left, what the radio has been doing,
// and the last hour minute by minute.
class AirtimeScreen : private LiveScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  enum Stat { Sent, Received, LastHour, Packets, STAT_COUNT };

  AppServices* _app = nullptr;
  lv_obj_t* _ring = nullptr;
  lv_obj_t* _percent = nullptr;
  lv_obj_t* _values[STAT_COUNT] = {};
  lv_obj_t* _chart = nullptr;
  BarSeries _bars = {};

  void tick() override;
};

}  // namespace touch
}  // namespace mishmesh

#endif
