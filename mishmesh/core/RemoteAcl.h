#pragma once

#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/PendingRequest.h>

namespace mishmesh {

// Who may log in to a repeater and as what. The list is a binary request, a
// change is a CLI command followed by a fresh list.
class RemoteAcl {
public:
  enum class Phase : uint8_t { Loading, Ready, Working };

  void begin(ContactsService* svc, const uint8_t* pubKey, uint32_t nowMs);
  void setPerms(const uint8_t* user, uint8_t perms, uint32_t nowMs);   // 0 removes
  void poll(uint32_t nowMs);

  Phase phase() const { return _phase; }
  const AccessListView& list() const { return _list; }
  const char* error() const { return _error; }

private:
  ContactsService* _svc = nullptr;
  uint8_t _pub[6] = {};
  AccessListView _list = {};
  Phase _phase = Phase::Loading;
  char _error[40] = {};
  PendingRequest _req;
  uint32_t _startSeq = 0;

  void fetch(uint32_t nowMs);
  void fail(const char* why);
};

// The levels offered for a user, in display order; the last one removes them.
static const int ACL_LEVEL_COUNT = 4;
extern const char* const ACL_LEVEL_LABELS[ACL_LEVEL_COUNT];
uint8_t aclLevelPerms(int level);
int aclLevelOf(uint8_t perms);   // -1 for none

void aclKeyHex(const uint8_t* pubKey, char out[13]);

}  // namespace mishmesh
