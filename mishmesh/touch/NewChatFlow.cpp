#ifdef MISHMESH_TOUCH_UI

#include "NewChatFlow.h"
#include <stdio.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/MsgTypes.h>

namespace mishmesh {
namespace touch {

bool reportJoin(Nav* nav, ChanResult r, const char* verb, const char* name) {
  char text[48];
  snprintf(text, sizeof(text), "%s %s", verb, name);
  nav->toast(r == ChanResult::Ok ? text : chanResultText(r));
  if (r != ChanResult::Ok) return false;
  nav->changed();
  return true;
}

void NewChatFlow::start(MessagesService* svc, Nav* nav) {
  _svc = svc;
  _nav = nav;
  int n = newChatActionCount(svc);
  for (int i = 0; i < n; i++) _rows[i] = newChatActionLabel(newChatActionAt(svc, i));
  nav->openSheet(_rows, n, picked, this);
}

void NewChatFlow::picked(void* ctx, int row) {
  NewChatFlow* self = (NewChatFlow*)ctx;
  Nav* nav = self->_nav;
  switch (newChatActionAt(self->_svc, row)) {
    case NewChatAction::Message:
      nav->openContactPicker("New message", ContactKind::Chat, contactPicked, self);
      break;
    case NewChatAction::CreatePrivate:
      nav->openTextEntry("Channel name", "", CHANNEL_NAME_MAX, channelNamed, self);
      break;
    case NewChatAction::JoinPrivate:
      nav->openJoinChannel();
      break;
    case NewChatAction::JoinPublic:
      reportJoin(nav, self->_svc->joinPublicChannel(), "Joined", "Public");
      break;
    case NewChatAction::JoinHashtag:
      nav->openTextEntry("Hashtag", "#", CHANNEL_NAME_MAX, hashtagEntered, self);
      break;
  }
}

void NewChatFlow::contactPicked(void* ctx, const ContactView& v) {
  Nav* nav = ((NewChatFlow*)ctx)->_nav;
  nav->replace();
  nav->openChat(directKey(v.pubKey), v.name);
}

bool NewChatFlow::channelNamed(void* ctx, const char* text) {
  NewChatFlow* self = (NewChatFlow*)ctx;
  if (text[0] == '\0') {
    self->_nav->toast("Name required");
    return false;
  }
  return reportJoin(self->_nav, self->_svc->createPrivateChannel(text), "Created", text);
}

bool NewChatFlow::hashtagEntered(void* ctx, const char* text) {
  NewChatFlow* self = (NewChatFlow*)ctx;
  if (text[0] == '\0' || (text[0] == '#' && text[1] == '\0')) {
    self->_nav->toast("Hashtag required");
    return false;
  }
  return reportJoin(self->_nav, self->_svc->joinHashtagChannel(text), "Joined", text);
}

}  // namespace touch
}  // namespace mishmesh

#endif
