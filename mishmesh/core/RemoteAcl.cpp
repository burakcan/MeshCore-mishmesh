#include <mishmesh/core/RemoteAcl.h>
#include <mishmesh/core/CliRequest.h>
#include <mishmesh/core/StrUtil.h>
#include <stdio.h>
#include <string.h>

namespace mishmesh {

static const uint32_t REPLY_TIMEOUT_MS = 20000;

const char* const ACL_LEVEL_LABELS[ACL_LEVEL_COUNT] = {"Read-only", "Read-write", "Admin", "Remove"};

uint8_t aclLevelPerms(int level) { return level >= 0 && level < 3 ? (uint8_t)(level + 1) : 0; }

int aclLevelOf(uint8_t perms) { return (int)(perms & 3) - 1; }

void aclKeyHex(const uint8_t* k, char out[13]) {
  snprintf(out, 13, "%02x%02x%02x%02x%02x%02x", k[0], k[1], k[2], k[3], k[4], k[5]);
}

void RemoteAcl::begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs) {
  _svc = svc;
  memcpy(_pub, pubKey, sizeof(_pub));
  _error[0] = '\0';
  _list = {};
  fetch(nowMs);
}

void RemoteAcl::fetch(uint32_t nowMs) {
  _phase = Phase::Loading;
  _req.timeoutMs = REPLY_TIMEOUT_MS;
  _req.begin(_svc ? _svc->accessListSeq() : 0, nowMs);
  if (_svc != nullptr) _svc->requestAccessList(_pub);
}

void RemoteAcl::setPerms(const uint8_t* user, uint8_t perms, uint32_t nowMs) {
  char key[13], cmd[40];
  aclKeyHex(user, key);
  snprintf(cmd, sizeof(cmd), "setperm %s %u", key, (unsigned)perms);
  _error[0] = '\0';
  _phase = Phase::Working;
  _startSeq = cliFire(_svc, _req, _pub, cmd, nowMs, REPLY_TIMEOUT_MS);
}

void RemoteAcl::fail(const char* why) {
  copyStr(_error, sizeof(_error), why);
  _phase = Phase::Ready;
}

void RemoteAcl::poll(uint32_t nowMs) {
  if (_svc == nullptr || _phase == Phase::Ready) return;
  if (_phase == Phase::Loading) {
    uint32_t seq = _svc->accessListSeq();
    PendingRequest::State st = _req.poll(seq, nowMs);
    if (st == PendingRequest::State::TimedOut) fail("No response");
    else if (st == PendingRequest::State::Ready) {
      if (_svc->latestAccessList(_pub, _list)) _phase = Phase::Ready;
      else _req.rearm(seq);
    }
    return;
  }
  bool ok = false;
  const char* reply = nullptr;
  CliPoll st = cliPoll(_svc, _req, _pub, _startSeq, nowMs, ok, reply);
  if (st == CliPoll::TimedOut) fail("No response");
  else if (st == CliPoll::Ready) {
    if (reply != nullptr && strncmp(reply, "OK", 2) == 0) fetch(nowMs);
    else fail(reply && reply[0] ? reply : "Failed");
  }
}

}  // namespace mishmesh
