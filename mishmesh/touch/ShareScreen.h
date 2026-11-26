#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/MessagesService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// A channel's join link as a QR code for the phone app, and its key in hex.
class ShareScreen {
public:
  lv_obj_t* build(MessagesService* messages, Nav* nav, const ConvoKey& key);

private:
  Nav* _nav = nullptr;
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
