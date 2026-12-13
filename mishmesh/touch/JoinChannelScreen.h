#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/NewChat.h>

namespace mishmesh {
namespace touch {

// Joining someone's private channel takes its name and its key.
class JoinChannelScreen : private LiveScreen {
public:
  // Forgets what an earlier visit typed; the shell calls it before pushing.
  void begin();
  lv_obj_t* build(MessagesService* messages, Nav* nav);

private:
  enum Row { Name, Key, Join };

  MessagesService* _svc = nullptr;
  char _name[CHANNEL_NAME_MAX + 1] = {};
  char _key[CHANNEL_KEY_HEX + 1] = {};

  void tapped(int id) override;
  static bool nameDone(void* ctx, const char* text);
  static bool keyDone(void* ctx, const char* text);
};

}  // namespace touch
}  // namespace mishmesh

#endif
