#pragma once

#include <stdint.h>
#include <mishmesh/core/PendingRequest.h>

namespace mishmesh {

struct ContactsService;

// The regions a repeater floods for, over its CLI. Changes apply at once but
// only survive its next reboot after save().
class RemoteRegions {
public:
  enum class Phase : uint8_t { Loading, Ready, Working };

  static const int MAX_REGIONS = 16;
  static const int NAME_CAP = 32;

  void begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs);
  void toggle(int i, uint32_t nowMs);
  void add(const char* name, uint32_t nowMs);
  void remove(const char* name, uint32_t nowMs);
  void save(uint32_t nowMs);
  void poll(uint32_t nowMs);

  Phase phase() const { return _phase; }
  int count() const { return _count; }
  const char* name(int i) const { return i >= 0 && i < _count ? _regions[i].name : ""; }
  bool allowed(int i) const { return i >= 0 && i < _count && _regions[i].allowed; }
  bool unsaved() const { return _unsaved; }
  // What the last request ended in: "" when it worked, else the reply.
  const char* error() const { return _error; }
  // True once after a save finished; error() tells how.
  bool takeSaved();

private:
  enum class Op : uint8_t { ListAllowed, ListDenied, Toggle, Edit, Save };
  struct Region {
    char name[NAME_CAP];
    bool allowed;
  };

  ContactsService* _svc = nullptr;
  uint8_t _pub[6] = {};
  Region _regions[MAX_REGIONS];
  int _count = 0;
  int _toggled = -1;
  Phase _phase = Phase::Loading;
  Op _op = Op::ListAllowed;
  bool _unsaved = false;
  bool _saved = false;
  char _error[40] = {};
  PendingRequest _req;
  uint32_t _startSeq = 0;

  void fire(Op op, const char* cmd, uint32_t nowMs);
  void fetch(uint32_t nowMs);
  void parse(const char* reply, bool allowed);
  void replied(const char* reply, uint32_t nowMs);
};

}  // namespace mishmesh
