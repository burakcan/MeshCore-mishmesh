#include <mishmesh/core/NewChat.h>
#include <ctype.h>

namespace mishmesh {

int newChatActionCount(const MessagesService* svc) {
  return svc != nullptr && !svc->publicChannelJoined() ? NEW_CHAT_ACTIONS_MAX : NEW_CHAT_ACTIONS_MAX - 1;
}

NewChatAction newChatActionAt(const MessagesService* svc, int i) {
  bool offerPublic = newChatActionCount(svc) == NEW_CHAT_ACTIONS_MAX;
  if (i >= (int)NewChatAction::JoinPublic && !offerPublic) i++;
  return i >= 0 && i < NEW_CHAT_ACTIONS_MAX ? (NewChatAction)i : NewChatAction::JoinHashtag;
}

const char* newChatActionLabel(NewChatAction a) {
  switch (a) {
    case NewChatAction::Message:       return "New message";
    case NewChatAction::CreatePrivate: return "Create private channel";
    case NewChatAction::JoinPrivate:   return "Join private channel";
    case NewChatAction::JoinPublic:    return "Join public channel";
    default:                           return "Join hashtag channel";
  }
}

bool isChannelKeyHex(const char* text) {
  int n = 0;
  for (; text[n] != '\0'; n++)
    if (!isxdigit((unsigned char)text[n])) return false;
  return n == CHANNEL_KEY_HEX;
}

const char* chanResultText(ChanResult r) {
  switch (r) {
    case ChanResult::Ok:        return "";
    case ChanResult::Full:      return "Channels full";
    case ChanResult::Invalid:   return "Invalid key";
    case ChanResult::Duplicate: return "Already joined";
    default:                    return "Failed";
  }
}

}  // namespace mishmesh
