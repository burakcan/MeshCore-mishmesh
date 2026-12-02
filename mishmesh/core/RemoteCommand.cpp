#include <mishmesh/core/RemoteCommand.h>
#include <mishmesh/core/ContactsService.h>
#include <stdlib.h>
#include <string.h>

namespace mishmesh {

void RemoteCommand::send(ContactsService* svc, const uint8_t* pubKey, const char* cmd, uint32_t nowMs) {
  _svc = svc;
  _reply = "";
  memcpy(_pub, pubKey, sizeof(_pub));
  _startSeq = svc != nullptr ? svc->cliSeq() : 0;
  if (svc == nullptr || !svc->sendCliCommand(_pub, cmd)) {
    _state = State::NotSent;
    return;
  }
  _req.timeoutMs = TIMEOUT_MS;
  _req.begin(_startSeq, nowMs);
  _state = State::Waiting;
}

RemoteCommand::State RemoteCommand::poll(uint32_t nowMs) {
  if (_state == State::NotSent) {
    _state = State::Idle;
    return State::NotSent;
  }
  if (_state != State::Waiting) return _state;
  switch (_req.poll(_svc->cliSeq(), nowMs)) {
    case PendingRequest::State::Ready: {
      bool ok = false;
      const char* r = nullptr;
      if (!_svc->cliResult(_pub, _startSeq, ok, r)) {
        _req.rearm(_svc->cliSeq());   // someone else's reply
        return State::Waiting;
      }
      _reply = r != nullptr ? r : "";
      _state = State::Idle;
      return State::Replied;
    }
    case PendingRequest::State::TimedOut:
      _state = State::Idle;
      return State::NoReply;
    default:
      return State::Waiting;
  }
}

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// "A1B2C3D4:120:-14" per line; "-none-" and a cut-off last line parse as nothing.
int parseNeighbors(const char* p, RemoteNeighbor* out, int cap) {
  int n = 0;
  while (p != nullptr && *p != '\0' && n < cap) {
    RemoteNeighbor& r = out[n];
    int i = 0;
    for (; i < 8 && hexVal(p[i]) >= 0; i += 2) {
      int lo = hexVal(p[i + 1]);
      if (lo < 0) break;
      r.key[i / 2] = (uint8_t)(hexVal(p[i]) << 4 | lo);
    }
    if (i == 8 && p[8] == ':') {
      char* end = nullptr;
      r.secsAgo = (uint32_t)strtoul(p + 9, &end, 10);
      if (*end == ':') {
        char* last = nullptr;
        r.snrX4 = (int8_t)strtol(end + 1, &last, 10);
        if (last != end + 1) n++;
      }
    }
    p = strchr(p, '\n');
    if (p != nullptr) p++;
  }
  return n;
}

}  // namespace mishmesh
