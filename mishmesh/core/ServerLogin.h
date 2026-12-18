#pragma once

#include <stdint.h>
#include <mishmesh/core/AppletStorage.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/PendingRequest.h>

namespace mishmesh {

// Logging in to a room or repeater: straight through when already logged in
// this power cycle, else with the remembered password, else the owner asks
// for one. Both UIs drive it with start() / submit() and then poll().
class ServerLogin {
public:
  enum class State : uint8_t { NeedPassword, Waiting, LoggedIn, Rejected, NoReply };

  static const int PASSWORD_MAX = 15;          // sendLogin() drops the rest
  static const uint32_t TIMEOUT_MS = 25000;    // a flood login crosses the mesh twice

  void target(ContactsService* svc, AppletStorage* storage, const uint8_t* pubKey, ContactKind kind);
  State start(uint32_t nowMs);
  void submit(const char* password, uint32_t nowMs);
  State poll(uint32_t nowMs);
  State state() const { return _state; }
  const char* password() const { return _password; }

  // Only a password typed this time is worth saving again.
  bool canRemember() const { return _typed && _storage != nullptr; }
  void remember();

private:
  ContactsService* _svc = nullptr;
  AppletStorage* _storage = nullptr;
  uint8_t _pub[PUBKEY_LEN] = {};
  ContactKind _kind = ContactKind::Room;
  char _password[PASSWORD_MAX + 1] = {};
  bool _typed = false;
  State _state = State::NeedPassword;
  PendingRequest _req;

  void send(uint32_t nowMs);
  void storageKey(char* out, int cap) const;
};

}  // namespace mishmesh
