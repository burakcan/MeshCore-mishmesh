#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/Applet.h>

namespace mishmesh {
namespace touch {

// Live device stats, the node's public key and the two factory resets.
class SystemInfoScreen : private LiveScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  enum Tap { ResetKeep, ResetAll };

  AppServices* _app = nullptr;
  lv_obj_t* _lines[SYSSTATS_MAX_LINES] = {};
  int _lineCount = 0;
  bool _keep = false;
  char _text[SYSSTATS_MAX_LINES][SYSSTATS_LINE_LEN];

  void tick() override;
  void tapped(int id) override;
  static void resetConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
