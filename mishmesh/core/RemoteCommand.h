#pragma once

#include <stdint.h>
#include <mishmesh/core/PendingRequest.h>

namespace mishmesh {

struct ContactsService;

// One admin CLI command to a logged-in server and its reply.
class RemoteCommand {
public:
  enum class State : uint8_t { Idle, Waiting, Replied, NoReply, NotSent };

  static const uint32_t TIMEOUT_MS = 20000;   // several hops there and back

  void send(ContactsService* svc, const uint8_t* pubKey, const char* cmd, uint32_t nowMs);
  // Replied, NoReply and NotSent are reported once, then the state is Idle.
  State poll(uint32_t nowMs);
  bool busy() const { return _state != State::Idle; }
  // The service's buffer: valid until the next reply from anyone.
  const char* reply() const { return _reply; }

private:
  ContactsService* _svc = nullptr;
  uint8_t _pub[6] = {};
  State _state = State::Idle;
  PendingRequest _req;
  uint32_t _startSeq = 0;
  const char* _reply = "";
};

// One line of the "neighbors" reply: the first bytes of the node's key, how
// long ago it was heard and at what SNR.
struct RemoteNeighbor {
  uint8_t key[4];
  uint32_t secsAgo;
  int8_t snrX4;
};
static const int REMOTE_NEIGHBORS_MAX = 12;   // the reply is cut at about nine
int parseNeighbors(const char* reply, RemoteNeighbor* out, int cap);

}  // namespace mishmesh
