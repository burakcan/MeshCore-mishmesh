#pragma once

#include <stddef.h>
#include <stdint.h>
#include <mishmesh/core/MessagesService.h>

namespace mishmesh {

// A chat list row that owns its text. ConvoView's name and preview point at
// buffers the next getConvo() call reuses, so anything that keeps a chat while
// reading others copies it into one of these.
struct ChatRow {
  ConvoKey key;
  bool     isChannel;
  char     name[33];
  char     preview[PREVIEW_LEN];
  uint16_t unread;
  uint16_t notifyUnread;
  uint32_t lastTime;
};

// i follows the service's order, newest first.
bool chatRowAt(const MessagesService& svc, int i, ChatRow& out);
bool findChat(const MessagesService& svc, const ConvoKey& key, ChatRow& out);
// The newest chat with unread messages that may notify (muted chats skipped).
// Returns its index, or -1.
int  firstNotifiableUnread(const MessagesService& svc, ChatRow& out);
// Shows the app's mention markup "@[name]" as "@name". Always terminates out.
void formatMentions(const char* in, char* out, size_t cap);

}  // namespace mishmesh
