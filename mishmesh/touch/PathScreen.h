#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/MessagesService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// How a message travelled: the relay chain of a received message, or the
// repeats heard of our own channel post.
class PathScreen {
public:
  lv_obj_t* build(MessagesService* messages, Nav* nav, const ConvoKey& key, int msgIndex);

private:
  Nav* _nav = nullptr;
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
