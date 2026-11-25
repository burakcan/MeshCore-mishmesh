#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/StrUtil.h>
#include <string.h>

namespace mishmesh {

bool chatRowAt(const MessagesService& svc, int i, ChatRow& out) {
  ConvoView v;
  if (!svc.getConvo(i, v)) return false;
  out.key = v.key;
  out.isChannel = v.isChannel;
  copyStr(out.name, sizeof(out.name), v.name ? v.name : "");
  copyStr(out.preview, sizeof(out.preview), v.preview ? v.preview : "");
  out.unread = v.unread;
  out.notifyUnread = v.notifyUnread;
  out.lastTime = v.lastTime;
  return true;
}

bool findChat(const MessagesService& svc, const ConvoKey& key, ChatRow& out) {
  for (int i = 0; i < svc.convoCount(); i++) {
    ConvoView v;
    if (svc.getConvo(i, v) && v.key.equals(key)) return chatRowAt(svc, i, out);
  }
  return false;
}

int firstNotifiableUnread(const MessagesService& svc, ChatRow& out) {
  for (int i = 0; i < svc.convoCount(); i++) {
    ConvoView v;
    if (svc.getConvo(i, v) && v.notifyUnread > 0) return chatRowAt(svc, i, out) ? i : -1;
  }
  return -1;
}

void formatMentions(const char* in, char* out, size_t cap) {
  if (cap == 0) return;
  size_t o = 0;
  while (*in && o + 1 < cap) {
    if (in[0] == '@' && in[1] == '[') {
      const char* close = strchr(in + 2, ']');
      if (close != nullptr) {
        out[o++] = '@';
        for (const char* p = in + 2; p < close && o + 1 < cap; p++) out[o++] = *p;
        in = close + 1;
        continue;
      }
    }
    out[o++] = *in++;
  }
  out[o] = '\0';
}

}  // namespace mishmesh
