#include <mishmesh/core/ServerLogin.h>
#include <mishmesh/core/StrUtil.h>
#include <stdio.h>
#include <string.h>

namespace mishmesh {

void ServerLogin::target(ContactsService* svc, AppletStorage* storage, const uint8_t* pubKey, ContactKind kind) {
  _svc = svc;
  _storage = storage;
  // Mono screens only carry the 6-byte prefix, which is all the service uses.
  memset(_pub, 0, sizeof(_pub));
  memcpy(_pub, pubKey, 6);
  _kind = kind;
  _password[0] = '\0';
  _typed = false;
  _state = State::NeedPassword;
  _req.reset();
}

void ServerLogin::storageKey(char* out, int cap) const {
  snprintf(out, cap, "%s%02x%02x%02x%02x%02x%02x", _kind == ContactKind::Repeater ? "repw" : "rmpw", _pub[0],
           _pub[1], _pub[2], _pub[3], _pub[4], _pub[5]);
}

ServerLogin::State ServerLogin::start(uint32_t nowMs) {
  if (_svc != nullptr && _svc->isLoggedIn(_pub)) return _state = State::LoggedIn;
  char key[24];
  storageKey(key, sizeof(key));
  uint8_t n = _storage ? _storage->load(key, (uint8_t*)_password, PASSWORD_MAX) : 0;
  _password[n] = '\0';
  if (n == 0) return _state = State::NeedPassword;
  _typed = false;
  send(nowMs);
  return _state;
}

void ServerLogin::submit(const char* password, uint32_t nowMs) {
  copyStr(_password, sizeof(_password), password);
  _typed = true;
  send(nowMs);
}

void ServerLogin::send(uint32_t nowMs) {
  _state = State::Waiting;
  _req.timeoutMs = TIMEOUT_MS;
  _req.begin(_svc ? _svc->loginSeq() : 0, nowMs);
  if (_svc != nullptr) _svc->login(_pub, _password);
}

ServerLogin::State ServerLogin::poll(uint32_t nowMs) {
  if (_state != State::Waiting || _svc == nullptr) return _state;
  uint32_t seq = _svc->loginSeq();
  PendingRequest::State st = _req.poll(seq, nowMs);
  if (st == PendingRequest::State::TimedOut) return _state = State::NoReply;
  if (st != PendingRequest::State::Ready) return _state;
  bool ok = false, admin = false;
  uint8_t perms = 0;
  if (!_svc->loginResult(_pub, ok, admin, perms)) {
    _req.rearm(seq);   // another server's answer
    return _state;
  }
  return _state = ok ? State::LoggedIn : State::Rejected;
}

void ServerLogin::remember() {
  if (!canRemember()) return;
  char key[24];
  storageKey(key, sizeof(key));
  _storage->save(key, (const uint8_t*)_password, (uint8_t)strlen(_password));
}

}  // namespace mishmesh
