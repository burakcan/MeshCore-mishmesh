#pragma once

#include <stdint.h>
#include <mishmesh/core/MessagesService.h>

namespace mishmesh {

// Per-chat settings both UIs offer, in the order both show them:
// Region, Notifications, [Share], Clear chat, Mark unread, Delete chat.
struct ChatActions {
  enum Action : uint8_t { Region, Notify, Share, Clear, MarkUnread, Delete };
  bool isChannel;
  explicit ChatActions(bool channel = false) : isChannel(channel) {}
  int count() const { return isChannel ? 6 : 5; }
  Action at(int i) const;
  const char* label(int i) const;
};

// Channels can follow mentions only; a DM is all or nothing.
int notifyLevelCount(bool channel);
NotifyLevel notifyLevelAt(bool channel, int row);
int notifyLevelRow(bool channel, NotifyLevel level);
const char* notifyLevelLabel(NotifyLevel level);

static const int WAKE_OVERRIDE_COUNT = 3;   // Default, On, Off
WakeOverride wakeOverrideAt(int row);
const char* wakeOverrideLabel(WakeOverride w);

// meshcore://channel/add?name=<percent-encoded name>&secret=<hex>, what the
// phone app scans. Returns the length written.
int channelShareUri(const char* name, const char* keyHex, char* out, int cap);

}  // namespace mishmesh
