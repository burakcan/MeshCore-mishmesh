#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>   // RadioConfig
#include <mishmesh/core/PendingRequest.h>

namespace mishmesh {

struct ContactsService;

// A repeater's radio parameters over its CLI: read with "get radio" and
// "get tx", written back in the same two steps, only what changed. New radio
// parameters take effect when the repeater reboots; TX power is live.
class RemoteRadio {
public:
  enum class Phase : uint8_t { Loading, Ready, Saving };

  void begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs);
  void save(uint32_t nowMs);
  void poll(uint32_t nowMs);

  Phase phase() const { return _phase; }
  const RadioConfig& config() const { return _cfg; }
  bool radioDirty() const { return _radioDirty; }
  bool txDirty() const { return _txDirty; }
  bool dirty() const { return _radioDirty || _txDirty; }
  bool loadFailed() const { return _loadFailed; }
  bool saveFailed() const { return _saveFailed; }
  bool needsReboot() const { return _needsReboot; }

  void setFrequency(float mhz);
  void setBandwidth(float khz);
  void setSf(uint8_t sf);
  void setCr(uint8_t cr);
  void setTxPower(int dbm);
  void setModem(float mhz, float khz, uint8_t sf, uint8_t cr);

private:
  enum class Step : uint8_t { Radio, Tx };

  ContactsService* _svc = nullptr;
  uint8_t _pub[6] = {};
  RadioConfig _cfg = {915.0f, 250.0f, 10, 5, 20, false};
  bool _radioDirty = false, _txDirty = false;
  bool _loadFailed = false, _saveFailed = false, _needsReboot = false;
  Phase _phase = Phase::Loading;
  Step _step = Step::Radio;
  PendingRequest _req;
  uint32_t _startSeq = 0;

  void fire(const char* cmd, uint32_t nowMs);
  void fireSet(Step step, uint32_t nowMs);
  void loaded(const char* reply, uint32_t nowMs);
  void saved(const char* reply, uint32_t nowMs);
};

}  // namespace mishmesh
