#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/MessageStore.h>

namespace mishmesh {
namespace touch {

// What a screen may ask of the shell: navigation and the shared overlays.
// Keeps screens from depending on the shell's stack and focus bookkeeping.
struct Nav {
  typedef void (*PickFn)(void* ctx, int row);
  typedef void (*ConfirmFn)(void* ctx);
  // Returning false keeps the entry open with what was typed.
  typedef bool (*TextFn)(void* ctx, const char* text);

  virtual ~Nav() {}
  // Pops levels screens (2 from a chat's settings lands on the Messages list).
  virtual void back(int levels = 1) = 0;
  // Compose for k, starting from the kept draft with seed in front of it.
  virtual void openCompose(const ConvoKey& k, const char* seed) = 0;
  virtual void openPath(const ConvoKey& k, int msgIndex) = 0;
  // A list sliding up from the bottom; picking a row closes it first.
  // checked marks the current choice, -1 for none.
  virtual void openSheet(const char* const* rows, int n, PickFn pick, void* ctx, int checked = -1) = 0;
  // Cancel / action dialog for something that cannot be undone (the action
  // button is the danger color); fn runs only on the action.
  virtual void confirm(const char* title, const char* body, const char* action, ConfirmFn fn,
                       void* ctx) = 0;
  virtual void alert(const char* title, const char* body) = 0;
  // App data changed outside the usual tick (a chat deleted): refresh now.
  virtual void changed() = 0;
  virtual void openChatSettings(const ConvoKey& k) = 0;
  virtual void openMessagesSettings() = 0;
  virtual void openShare(const ConvoKey& k) = 0;
  virtual void openQuickReplies() = 0;
  // name titles a chat that has no messages yet.
  virtual void openChat(const ConvoKey& k, const char* name) = 0;
  virtual void openContact(const uint8_t* pubKey) = 0;
  virtual void openTelemetry(const uint8_t* pubKey) = 0;
  virtual void openDiscover() = 0;
  virtual void openContactsSettings() = 0;
  // A text field over the keyboard; done gets the text when Done is tapped.
  virtual void openTextEntry(const char* title, const char* initial, int maxBytes, TextFn done, void* ctx) = 0;
};

}  // namespace touch
}  // namespace mishmesh

#endif
