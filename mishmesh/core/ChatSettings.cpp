#include "ChatSettings.h"

namespace mishmesh {

ChatActions::Action ChatActions::at(int i) const {
  Action seq[7];
  int n = 0;
  seq[n++] = Region;
  seq[n++] = Notify;
  if (isChannel) seq[n++] = Share;
  seq[n++] = Clear;
  seq[n++] = MarkUnread;
  if (offersAllRead) seq[n++] = MarkAllRead;
  seq[n++] = Delete;
  return i >= 0 && i < n ? seq[i] : Delete;
}

const char* ChatActions::label(int i) const {
  switch (at(i)) {
    case Region: return "Region";
    case Notify: return "Notifications";
    case Share: return "Share";
    case Clear: return "Clear chat";
    case MarkUnread: return "Mark unread";
    case MarkAllRead: return "Mark all read";
    default: return "Delete chat";
  }
}

int notifyLevelCount(bool channel) { return channel ? 3 : 2; }

NotifyLevel notifyLevelAt(bool channel, int row) {
  if (row <= 0) return NotifyLevel::All;
  if (channel && row == 1) return NotifyLevel::MentionsOnly;
  return NotifyLevel::Mute;
}

int notifyLevelRow(bool channel, NotifyLevel level) {
  for (int i = 0; i < notifyLevelCount(channel); i++)
    if (notifyLevelAt(channel, i) == level) return i;
  return 0;
}

const char* notifyLevelLabel(NotifyLevel level) {
  switch (level) {
    case NotifyLevel::MentionsOnly: return "Mentions only";
    case NotifyLevel::Mute: return "Mute";
    default: return "All";
  }
}

WakeOverride wakeOverrideAt(int row) {
  return row == 1 ? WakeOverride::On : row == 2 ? WakeOverride::Off : WakeOverride::Default;
}

const char* wakeOverrideLabel(WakeOverride w) {
  return w == WakeOverride::On ? "On" : w == WakeOverride::Off ? "Off" : "Default";
}

int channelShareUri(const char* name, const char* keyHex, char* out, int cap) {
  static const char PREFIX[] = "meshcore://channel/add?name=";
  static const char MID[] = "&secret=";
  static const char HEX[] = "0123456789ABCDEF";
  int last = cap - 1;
  int p = 0;
  for (const char* s = PREFIX; *s && p < last; ++s) out[p++] = *s;
  // RFC 3986 unreserved characters pass; the rest (spaces, the '#' of a
  // hashtag channel) are percent-encoded so a URI parser keeps them.
  for (const char* s = name; *s && p < last - 3; ++s) {
    unsigned char ch = (unsigned char)*s;
    bool unreserved = (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
                      ch == '-' || ch == '_' || ch == '.' || ch == '~';
    if (unreserved) {
      out[p++] = (char)ch;
    } else {
      out[p++] = '%';
      out[p++] = HEX[ch >> 4];
      out[p++] = HEX[ch & 0x0F];
    }
  }
  for (const char* s = MID; *s && p < last; ++s) out[p++] = *s;
  for (const char* s = keyHex; *s && p < last; ++s) out[p++] = *s;
  out[p] = '\0';
  return p;
}

}  // namespace mishmesh
