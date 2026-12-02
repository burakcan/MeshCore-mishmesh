#include <mishmesh/core/RemoteRegions.h>
#include <mishmesh/core/CliRequest.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/StrUtil.h>
#include <stdio.h>
#include <string.h>

namespace mishmesh {

static const uint32_t REPLY_TIMEOUT_MS = 20000;

void RemoteRegions::begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs) {
  _svc = svc;
  memcpy(_pub, pubKey, sizeof(_pub));
  _unsaved = _saved = false;
  _error[0] = '\0';
  fetch(nowMs);
}

void RemoteRegions::fire(Op op, const char* cmd, uint32_t nowMs) {
  _op = op;
  _phase = op == Op::ListAllowed || op == Op::ListDenied ? Phase::Loading : Phase::Working;
  _startSeq = cliFire(_svc, _req, _pub, cmd, nowMs, REPLY_TIMEOUT_MS);
}

void RemoteRegions::fetch(uint32_t nowMs) {
  _count = 0;
  fire(Op::ListAllowed, "region list allowed", nowMs);
}

void RemoteRegions::toggle(int i, uint32_t nowMs) {
  if (i < 0 || i >= _count) return;
  char cmd[48];
  snprintf(cmd, sizeof(cmd), "region %s %s", _regions[i].allowed ? "denyf" : "allowf", _regions[i].name);
  _error[0] = '\0';
  _toggled = i;
  fire(Op::Toggle, cmd, nowMs);
}

void RemoteRegions::add(const char* name, uint32_t nowMs) {
  char cmd[48];
  snprintf(cmd, sizeof(cmd), "region put %.*s", NAME_CAP - 1, name);
  _error[0] = '\0';
  fire(Op::Edit, cmd, nowMs);
}

void RemoteRegions::remove(const char* name, uint32_t nowMs) {
  char cmd[48];
  snprintf(cmd, sizeof(cmd), "region remove %.*s", NAME_CAP - 1, name);
  _error[0] = '\0';
  fire(Op::Edit, cmd, nowMs);
}

void RemoteRegions::save(uint32_t nowMs) {
  _error[0] = '\0';
  fire(Op::Save, "region save", nowMs);
}

bool RemoteRegions::takeSaved() {
  bool s = _saved;
  _saved = false;
  return s;
}

void RemoteRegions::parse(const char* reply, bool allowed) {
  if (strcmp(reply, "-none-") == 0) return;
  while (*reply != '\0' && _count < MAX_REGIONS) {
    size_t len = strcspn(reply, ",");
    if (len > 0) {
      Region& r = _regions[_count++];
      copyStr(r.name, len + 1 < sizeof(r.name) ? len + 1 : sizeof(r.name), reply);
      r.allowed = allowed;
    }
    reply += len;
    if (*reply == ',') reply++;
  }
}

void RemoteRegions::poll(uint32_t nowMs) {
  if (_svc == nullptr || _phase == Phase::Ready) return;
  bool ok = false;
  const char* reply = nullptr;
  CliPoll st = cliPoll(_svc, _req, _pub, _startSeq, nowMs, ok, reply);
  if (st == CliPoll::Ready) {
    replied(reply ? reply : "", nowMs);
  } else if (st == CliPoll::TimedOut) {
    copyStr(_error, sizeof(_error), "No response");
    _saved = _op == Op::Save;
    _phase = Phase::Ready;
  }
}

void RemoteRegions::replied(const char* reply, uint32_t nowMs) {
  if (_op == Op::ListAllowed) {
    parse(reply, true);
    fire(Op::ListDenied, "region list denied", nowMs);
    return;
  }
  _phase = Phase::Ready;
  if (_op == Op::ListDenied) {
    parse(reply, false);
    return;
  }
  bool ok = strncmp(reply, "OK", 2) == 0;
  if (!ok) copyStr(_error, sizeof(_error), reply[0] ? reply : "Failed");
  if (_op == Op::Save) {
    _saved = true;
    if (ok) _unsaved = false;
    return;
  }
  if (!ok) return;
  _unsaved = true;
  if (_op == Op::Toggle) _regions[_toggled].allowed = !_regions[_toggled].allowed;
  else fetch(nowMs);
}

}  // namespace mishmesh
