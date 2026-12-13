#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/NewChat.h>

namespace mishmesh {
namespace touch {

// The Messages list's plus button: a sheet of ways to start a chat, and
// where each one leads.
class NewChatFlow {
public:
  void start(MessagesService* messages, Nav* nav);

private:
  MessagesService* _svc = nullptr;
  Nav* _nav = nullptr;
  const char* _rows[NEW_CHAT_ACTIONS_MAX] = {};

  static void picked(void* ctx, int row);
  static void contactPicked(void* ctx, const ContactView& v);
  static bool channelNamed(void* ctx, const char* text);
  static bool hashtagEntered(void* ctx, const char* text);
};

// "Joined Public" or why not; true when the channel is there now.
bool reportJoin(Nav* nav, ChanResult r, const char* verb, const char* name);

}  // namespace touch
}  // namespace mishmesh

#endif
