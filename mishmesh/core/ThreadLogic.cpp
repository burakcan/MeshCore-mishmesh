#include "ThreadLogic.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/core/RetryEngine.h>

namespace mishmesh {

void messageStatusText(const MessageView& m, char* buf, int cap) {
  if (m.isChannel) {
    if (m.heardCount) snprintf(buf, cap, "Heard %u", (unsigned)m.heardCount);
    else snprintf(buf, cap, "Sent");
  } else if (m.status == ST_DELIVERED) {
    snprintf(buf, cap, "Delivered %.1fs", m.tripTimeMs / 1000.0);
  } else if (m.status == ST_FAILED) {
    snprintf(buf, cap, "Failed");
  } else if (m.retryAttempt > 0) {
    snprintf(buf, cap, "Retrying %u/%u", (unsigned)m.retryAttempt, (unsigned)RetryEngine::MAX_RETRIES);
  } else {
    snprintf(buf, cap, "Sent");
  }
}

int firstUnreadIndex(const MessagesService& svc, const ConvoKey& k, int unread, int n) {
  if (unread <= 0) return -1;
  int i = n - 1;
  MessageView mv;
  for (; i >= 0; i--) {
    if (!svc.getMessage(k, i, mv) || mv.outbound) continue;
    if (--unread == 0) break;
  }
  return i < 0 ? 0 : i;
}

MsgActions MsgActions::forMessage(const MessageView& m) {
  MsgActions a;
  a.hasPath = m.kind == KIND_INBOUND || m.kind == KIND_OUT_CHAN;
  a.repeats = m.kind == KIND_OUT_CHAN;
  // Where auto-retry cannot help.
  a.canResend = (m.kind == KIND_OUT_DM && m.status == ST_FAILED) ||
                (m.kind == KIND_OUT_CHAN && m.heardCount == 0);
  return a;
}

int MsgActions::count() const { return 2 + (canResend ? 1 : 0) + (hasPath ? 1 : 0); }

MsgActions::Action MsgActions::at(int i) const {
  Action seq[4];
  int n = 0;
  seq[n++] = Reply;
  if (canResend) seq[n++] = Resend;
  seq[n++] = Delete;
  if (hasPath) seq[n++] = Path;
  return i >= 0 && i < n ? seq[i] : Delete;
}

const char* MsgActions::label(int i) const {
  switch (at(i)) {
    case Reply: return "Reply";
    case Resend: return "Resend";
    case Delete: return "Delete";
    default: return repeats ? "Heard Repeats" : "View Path";
  }
}

void replySeed(const ConvoKey& k, const MessageView& m, char* out, int cap) {
  if (cap <= 0) return;
  out[0] = '\0';
  if (k.type == 1 && m.senderName != nullptr && m.senderName[0] != '\0')
    snprintf(out, cap, "@[%s] ", m.senderName);
}

int bodyLimit(const ConvoKey& k, const char* nodeName) {
  if (k.type != 1) return MAX_TEXT;
  int n = nodeName != nullptr ? (int)strlen(nodeName) : 0;
  int room = MAX_TEXT - n - 2;
  return room > 0 ? room : 0;
}

int utf8FitLen(const char* s, int maxBytes) {
  int len = (int)strlen(s);
  if (len <= maxBytes) return len;
  int i = maxBytes;
  // Back up over continuation bytes to the start of the letter that does not fit.
  while (i > 0 && ((uint8_t)s[i] & 0xC0) == 0x80) i--;
  return i;
}

void hopLabel(const MessagesService& svc, const uint8_t* hash, uint8_t size, char* out, int cap) {
  const char* name = nullptr;
  uint8_t known = 0;
  if (svc.resolveHop(hash, size, name, known) && name != nullptr && name[0] != '\0') {
    snprintf(out, cap, "%s", name);
    return;
  }
  int used = 0;
  out[0] = '\0';
  for (uint8_t i = 0; i < size && used + 2 < cap; i++) used += snprintf(out + used, cap - used, "%02X", hash[i]);
}

void pathTitle(const MessageView& m, char* out, int cap) {
  if (m.kind == KIND_OUT_CHAN) {
    if (m.heardCount == 0) snprintf(out, cap, "Heard repeats");
    else if (m.heardCount == 1) snprintf(out, cap, "Heard 1 time");
    else snprintf(out, cap, "Heard %u times", (unsigned)m.heardCount);
  } else if (m.hops == 0) {
    snprintf(out, cap, "Direct");
  } else if (m.hops == 1) {
    snprintf(out, cap, "Path: 1 hop");
  } else {
    snprintf(out, cap, "Path: %u hops", (unsigned)m.hops);
  }
}

}  // namespace mishmesh
