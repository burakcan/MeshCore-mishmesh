#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>

namespace mishmesh {

class WifiService;

namespace touch {

// The switch, then the networks in range: tap one to join it (asking for a
// password the first time) or to forget a saved one.
class WifiScreen : private LiveScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  enum Tap { Scan = -2, Switch };   // below the networks' numbers

  WifiService* _wifi = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _switch = nullptr;
  lv_obj_t* _scan = nullptr;
  uint32_t _builtSeq = 0;
  char _picked[33] = {0};

  void fill();
  void addNetwork(int i);

  void pick(int i);
  void tick() override;
  void tapped(int id) override;
  static void savedPicked(void* ctx, int row);
  static bool passwordDone(void* ctx, const char* text);
};

}  // namespace touch
}  // namespace mishmesh

#endif
