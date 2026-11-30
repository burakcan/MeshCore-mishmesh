#pragma once

#include <mishmesh/core/MessagesService.h>

namespace mishmesh {

// The ways to start a conversation, in the order both UIs list them. Joining
// Public is only offered while it is not joined.
enum class NewChatAction : uint8_t { Message, CreatePrivate, JoinPrivate, JoinPublic, JoinHashtag };
static const int NEW_CHAT_ACTIONS_MAX = 5;

int newChatActionCount(const MessagesService* svc);
NewChatAction newChatActionAt(const MessagesService* svc, int i);
const char* newChatActionLabel(NewChatAction a);

static const int CHANNEL_NAME_MAX = 31;   // ChannelDetails::name with its NUL is 32
static const int CHANNEL_KEY_HEX = 32;    // a 16-byte secret written out
bool isChannelKeyHex(const char* text);

// Why a create or join did not happen; "" for Ok.
const char* chanResultText(ChanResult r);

}  // namespace mishmesh
