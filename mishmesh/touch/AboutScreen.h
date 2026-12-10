#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>

namespace mishmesh {
namespace touch {

class AboutScreen : private LiveScreen {
public:
  lv_obj_t* build(AppServices* app, Nav* nav);
};

}  // namespace touch
}  // namespace mishmesh

#endif
