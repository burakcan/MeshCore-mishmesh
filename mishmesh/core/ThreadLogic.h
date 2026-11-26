#pragma once

#include <stdint.h>
#include <mishmesh/core/MessagesService.h>

namespace mishmesh {

// Thread behavior both UIs share: what a message says about itself, which
// actions it offers, and how much text a chat accepts.

// "Sent", "Heard 3", "Delivered 1.2s", "Retrying 2/5", "Failed".
void messageStatusText(const MessageView& m, char* buf, int cap);

// Only inbound messages raise the unread count, so the unread run is the last
// `unread` inbound messages. -1 when nothing is unread; 0 when more unread are
// claimed than inbound messages exist.
int firstUnreadIndex(const MessagesService& svc, const ConvoKey& k, int unread, int n);

// The per-message action list, in the order both UIs show it:
// Reply, [Resend], Delete, [Path].
struct MsgActions {
  enum Action : uint8_t { Reply, Resend, Delete, Path };
  bool hasPath = false;
  bool repeats = false;     // our channel post: the path view lists heard repeats
  bool canResend = false;   // a DM out of retries, or a channel post nobody repeated
  static MsgActions forMessage(const MessageView& m);
  int count() const;
  Action at(int i) const;
  const char* label(int i) const;
};

// "@[name] " for a channel post (the app's mention format), else "".
void replySeed(const ConvoKey& k, const MessageView& m, char* out, int cap);

// Bytes of body text a chat takes. MeshCore sends a channel post as
// "<name>: <text>" and cuts the whole string at 160 bytes.
int bodyLimit(const ConvoKey& k, const char* nodeName);
// How many leading bytes of s fit in maxBytes without splitting a letter.
int utf8FitLen(const char* s, int maxBytes);

// A repeater's name when known, else its hash in hex.
void hopLabel(const MessagesService& svc, const uint8_t* hash, uint8_t size, char* out, int cap);
// Title of the path view: "Direct", "Path: 2 hops", "Heard 3 times", ...
void pathTitle(const MessageView& m, char* out, int cap);

}  // namespace mishmesh
