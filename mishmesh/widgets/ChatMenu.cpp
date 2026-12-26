// mishmesh/widgets/ChatMenu.cpp
#include <mishmesh/widgets/ChatMenu.h>
#include <stdio.h>

namespace mishmesh {

ChatMenu::Result ChatMenu::activate(MessagesService* svc, const char*& toast) {
  toast = nullptr;
  _svc = svc;
  if (!svc) return Result::None;
  switch (_model.actionAt(_menu.selected())) {
    case Model::ARegion: return Result::EditRegion;   // caller opens the region editor (keypad)
    case Model::ANotify: return Result::EditNotify;   // caller pushes ChatNotifyApplet
    case Model::AShare:  return Result::Share;         // caller pushes ChannelShareApplet
    case Model::AMarkUnread: svc->markUnread(_key); toast = "Marked unread"; return Result::None;
    case Model::AMarkAllRead: svc->markAllRead(); toast = "All marked read"; return Result::None;
    case Model::AClear:  _confirm.configure("Clear this chat?");   _confirming = true; return Result::None;
    default:             _confirm.configure("Delete this chat?");  _confirming = true; return Result::None;
  }
}

bool ChatMenu::onInput(InputEvent ev) {
  if (!_confirming) return _menu.onInput(ev);

  if (_confirm.onInput(ev)) {
    ConfirmResult r = _confirm.result();
    if (r == ConfirmResult::Confirmed) {
      if (_model.actionAt(_menu.selected()) == Model::AClear) {   // Clear chat
        if (_svc) _svc->clearConvo(_key);
        _toast = "Chat cleared"; _pending = Result::Cleared;
      } else {                            // Delete chat
        if (_svc) _svc->deleteConvo(_key);
        _toast = "Chat deleted"; _pending = Result::Deleted;
      }
      _confirming = false; _confirm.reset();
    } else if (r == ConfirmResult::Cancelled) {
      _confirming = false; _confirm.reset();   // back to the action list, nothing done
    }
  }
  return true;   // swallow all input while the dialog is up
}

}  // namespace mishmesh
