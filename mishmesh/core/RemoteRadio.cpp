#include <mishmesh/core/RemoteRadio.h>
#include <mishmesh/core/CliRequest.h>
#include <mishmesh/core/ContactsService.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace mishmesh {

static const uint32_t REPLY_TIMEOUT_MS = 20000;

void RemoteRadio::begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs) {
  _svc = svc;
  memcpy(_pub, pubKey, sizeof(_pub));
  _radioDirty = _txDirty = _loadFailed = _saveFailed = _needsReboot = false;
  _phase = Phase::Loading;
  _step = Step::Radio;
  fire("get radio", nowMs);
}

void RemoteRadio::fire(const char* cmd, uint32_t nowMs) {
  _startSeq = cliFire(_svc, _req, _pub, cmd, nowMs, REPLY_TIMEOUT_MS);
}

void RemoteRadio::fireSet(Step step, uint32_t nowMs) {
  char cmd[48];
  if (step == Step::Radio)
    snprintf(cmd, sizeof(cmd), "set radio %g %g %u %u", (double)_cfg.freqMhz, (double)_cfg.bwKhz,
             (unsigned)_cfg.sf, (unsigned)_cfg.cr);
  else
    snprintf(cmd, sizeof(cmd), "set tx %d", (int)_cfg.txPowerDbm);
  _step = step;
  _phase = Phase::Saving;
  fire(cmd, nowMs);
}

void RemoteRadio::save(uint32_t nowMs) {
  _saveFailed = _needsReboot = false;
  if (_radioDirty) fireSet(Step::Radio, nowMs);
  else if (_txDirty) fireSet(Step::Tx, nowMs);
}

void RemoteRadio::poll(uint32_t nowMs) {
  if (_svc == nullptr || _phase == Phase::Ready) return;
  bool ok = false;
  const char* reply = nullptr;
  CliPoll st = cliPoll(_svc, _req, _pub, _startSeq, nowMs, ok, reply);
  if (st == CliPoll::Ready) {
    if (_phase == Phase::Loading) loaded(reply ? reply : "", nowMs);
    else saved(reply ? reply : "", nowMs);
  } else if (st == CliPoll::TimedOut) {
    if (_phase == Phase::Saving) {
      _saveFailed = true;
      _phase = Phase::Ready;
    } else if (_step == Step::Radio) {
      _loadFailed = true;
      _step = Step::Tx;
      fire("get tx", nowMs);
    } else {
      _loadFailed = true;
      _phase = Phase::Ready;
    }
  }
}

void RemoteRadio::loaded(const char* reply, uint32_t nowMs) {
  if (reply[0] == '>' && reply[1] == ' ') reply += 2;
  if (_step == Step::Tx) {
    _cfg.txPowerDbm = (int8_t)atoi(reply);
    _phase = Phase::Ready;
    return;
  }
  float mhz = 0, khz = 0;
  unsigned sf = 0, cr = 0;
  int n = sscanf(reply, "%f,%f,%u,%u", &mhz, &khz, &sf, &cr);
  if (n >= 1) _cfg.freqMhz = mhz;
  if (n >= 2) _cfg.bwKhz = khz;
  if (n >= 3) _cfg.sf = (uint8_t)sf;
  if (n >= 4) _cfg.cr = (uint8_t)cr;
  else _loadFailed = true;
  _step = Step::Tx;
  fire("get tx", nowMs);
}

void RemoteRadio::saved(const char* reply, uint32_t nowMs) {
  _phase = Phase::Ready;
  if (strncmp(reply, "OK", 2) != 0) {
    _saveFailed = true;
  } else if (_step == Step::Tx) {
    _txDirty = false;
  } else {
    _radioDirty = false;
    _needsReboot = true;
    if (_txDirty) fireSet(Step::Tx, nowMs);
  }
}

void RemoteRadio::setFrequency(float mhz) {
  _cfg.freqMhz = mhz < 150.0f ? 150.0f : mhz > 2500.0f ? 2500.0f : mhz;
  _radioDirty = true;
}

void RemoteRadio::setBandwidth(float khz) {
  _cfg.bwKhz = khz;
  _radioDirty = true;
}

void RemoteRadio::setSf(uint8_t sf) {
  _cfg.sf = sf;
  _radioDirty = true;
}

void RemoteRadio::setCr(uint8_t cr) {
  _cfg.cr = cr;
  _radioDirty = true;
}

void RemoteRadio::setTxPower(int dbm) {
  _cfg.txPowerDbm = (int8_t)(dbm < -9 ? -9 : dbm > 30 ? 30 : dbm);
  _txDirty = true;
}

void RemoteRadio::setModem(float mhz, float khz, uint8_t sf, uint8_t cr) {
  _cfg.freqMhz = mhz;
  _cfg.bwKhz = khz;
  _cfg.sf = sf;
  _cfg.cr = cr;
  _radioDirty = true;
}

}  // namespace mishmesh
