// mishmesh/core/MessageStore.h
#pragma once
// Shared type definitions - split to MsgTypes.h so MsgCodec.h and
// ConvoIndex.h can include them without creating a circular dependency
// with this file.
#include "MsgTypes.h"
#include "MsgCodec.h"
#include "ConvoIndex.h"
#include "MsgLogBackend.h"
#include "MsgSpacePolicy.h"

namespace mishmesh {

class MessageStore {
public:
  static const uint32_t MSG_FLASH_BUDGET = 1200u * 1024;  // global log budget in bytes

  MessageStore() { reset(); }
  void reset();
  // Wire up the backend before use. Loads the saved index from the backend;
  // falls back to rebuildIndex() if the index blob is absent or corrupt.
  void begin(MsgLogBackend* b);
  // What to leave free on a backend shared with other files. Set before begin()
  // so a store that is already over it is trimmed on the way up.
  void setSpacePolicy(const MsgSpacePolicy& p) { _space = p; }
  // Evict whole chats, oldest first, until the backend has `bytes` free on top
  // of the reserve. For the owner of another file there, before that file grows.
  void makeRoom(uint32_t bytes);
  // Persist the in-RAM index to the backend's index blob.
  void saveIndex();

  // ---- capture ----
  void appendInbound(const ConvoKey& key, const char* text, uint16_t textLen,
                     uint32_t senderTime, uint32_t recvTime,
                     int8_t snrx4, const uint8_t* path, uint8_t pathLen);
  void appendOutboundDM(const ConvoKey& key, const char* text, uint16_t textLen,
                        uint32_t senderTime, uint32_t sendTime,
                        uint32_t expectedAck, uint32_t sentMillis);
  void appendOutboundChannel(const ConvoKey& key, const char* text, uint16_t textLen,
                             uint32_t senderTime, uint32_t sendTime);
  void markDelivered(uint32_t expectedAck, uint16_t tripTimeMs);
  void markFailed(const ConvoKey& key, uint32_t senderTime);
  void updateExpectedAck(const ConvoKey& key, uint32_t senderTime, uint32_t newAck);
  void addRepeat(const ConvoKey& key, uint32_t senderTime,
                 int8_t snrx4, const uint8_t* path, uint8_t pathLen);

  // ---- queries ----
  int  convoCount() const;                              // recency-sorted (newest first)
  bool getConvo(int index, ConvoSummary& out) const;
  uint16_t totalUnread() const;
  uint16_t totalNotifyUnread() const;
  int  messageCount(const ConvoKey& key) const;
  bool getMessage(const ConvoKey& key, int index, MsgRecord& out) const;  // index 0 = oldest
  // Streams this chat's messages in order (0 = oldest) in ONE forward pass over
  // the flash log - O(n) reads total, vs O(n^2) for n separate getMessage() calls.
  // The record passed to cb is valid only until cb returns (shared scratch buffer).
  void forEachMessage(const ConvoKey& key,
                      void (*cb)(void* ctx, int index, const MsgRecord& rec),
                      void* ctx) const;
  void setActiveConvo(const ConvoKey& key);
  void clearActiveConvo();
  bool activeConvo(ConvoKey& out) const;
  bool lastInbound(ConvoKey& out) const;

  int  repeatCount(const ConvoKey& key, int msgIndex) const;
  bool getRepeat(const ConvoKey& key, int msgIndex, int r, RepeatRec& out) const;

  int  pendingDMCount() const;
  bool getPendingDM(int index, ConvoKey& outKey, uint32_t& outSenderTime) const;
  // Answers "is each of these outbound DMs still pending?" for the n (key,
  // senderTime) pairs, in one walk per distinct chat log. Drives the auto-retry
  // scan, which runs every few seconds.
  void checkPendingDMs(const ConvoKey* keys, const uint32_t* times,
                       bool* stillPending, int n) const;
  // Settle outbound DMs left pending by an earlier session as failed. Call once
  // after begin(). Costs no flash I/O: it only records where each DM log ended,
  // and reads report a pending record below that mark as failed.
  void failStalePendingDMs();
  int  getDMText(const ConvoKey& key, uint32_t senderTime, char* buf, int cap) const;

  void deleteMessage(const ConvoKey& key, int index);
  void clearConvo(const ConvoKey& key);    // empties messages, keeps the chat in the list
  void deleteConvo(const ConvoKey& key);   // empties messages AND removes the chat
  void markUnread(const ConvoKey& key);
  void markAllRead();
  void markNotifiable(const ConvoKey& key);
  void ensureChannel(uint8_t channelIdx);

  uint32_t seq() const { return _seq; }

private:
  MsgLogBackend* _backend;
  ConvoIndex     _index;
  uint32_t       _seq;

  // Decode a packed record at `r` into `out` (out.text/path point into `r`).
  void decodeRecord(const uint8_t* r, const ConvoKey& key, MsgRecord& out) const;
  uint32_t staleBytesOf(const ConvoKey& key) const;
  // `r` holds the record at byte `off` of its log; rewrites its status in the
  // buffer (not on flash) if it is a stale pending DM.
  static void settleStale(uint8_t* r, uint32_t off, uint32_t staleBytes);

  // Open-chat window: holds the tail records of the active convo that fit WINDOW_BYTES.
  // getMessage() zero-copies from here for recent messages, pages older ones via _recBuf.
  static const int WINDOW_BYTES = 5120;
  mutable uint8_t  _arena[WINDOW_BYTES];
  mutable ConvoKey _windowKey;
  mutable bool     _windowValid;
  mutable uint16_t _winOffs[PER_CHAT_CAP];  // in-arena offsets for each windowed record
  mutable int      _winCount;               // records in window
  mutable int      _winFirst;              // full-sequence index of first windowed record
  mutable int      _winTotal;              // total live records in the chat

  mutable uint8_t _recBuf[codec::MAX_REC]; // scratch for single-record reads (paging)
  // Word-aligned: LittleFS programs/reads this blob directly from here on a large
  // single transfer, and the nRF52840 QSPI DMA rejects a non-word-aligned RAM source.
  // Without alignas, the odd-sized _recBuf leaves _idxBuf unaligned and every index
  // write silently fails (wrote=0) - the on-device unread-count persistence bug.
  alignas(uint32_t) uint8_t _idxBuf[4096];   // serialised ConvoIndex (MIDX blob, ~3911 bytes max)

  struct Tracked {
    bool     used;
    ConvoKey key;
    uint32_t senderTime;
    uint8_t  kind;
    uint32_t expectedAck;
    RepeatRec repeats[MAX_REPEATS];
    uint8_t  rptStore[MAX_REPEATS][MAX_PATH_BYTES];
    uint8_t  rptCount;
  };
  Tracked _tracked[MAX_TRACKED];

  bool _hasActive;
  ConvoKey _active;
  bool _hasLastInbound;
  ConvoKey _lastInbound;

  Tracked* openTracked(const ConvoKey& key, uint32_t senderTime, uint8_t kind);
  Tracked* findTracked(const ConvoKey& key, uint32_t senderTime);

  MsgSpacePolicy _space;

  static const int ROTATE_DROP = 16;      // records dropped per rotation
  static const int BOOT_EVICT_MAX = 8;    // chats begin() may delete; the rest go on later appends

  // True while an append of `need` bytes has to wait for something to be evicted.
  bool mustEvict(uint32_t need) const;
  // Delete the least-recently-active chat that has a log. False if there is none.
  bool evictOldest();
  void evictChat(const ConvoKey& victim);
  // Drop the first `n` live records of a log (all of them if it has fewer).
  // Anything but DROP_OK leaves log and index untouched.
  enum DropResult { DROP_OK, DROP_NO_ROOM, DROP_FAILED };
  DropResult dropOldest(const ConvoKey& key, int n);
  // Truncate a log to nothing, keeping its chat listed. Needs no free space.
  bool emptyLog(const ConvoKey& key);
  // Make room for `need` bytes in `key` at the expense of other chats, oldest
  // first, and of this chat's own oldest messages. False if that is not enough.
  bool ensureSpace(const ConvoKey& key, uint32_t need);

  ConvoSummary& ensureSlot(const ConvoKey& key);
  void rebuildIndex();
  // Bring the loaded index back in step with what is actually on flash.
  void reconcileIndex();
  // One log file's shape from a single forward walk, shared by rebuild and
  // reconcile. `after` is a live-record index: inboundAfter counts the inbound
  // records at or past it, which is how reconcile finds what a short blob missed.
  struct LogScan {
    int      liveCount;
    int      inboundAfter;
    uint32_t maxTime;
    uint32_t validEnd;      // bytes up to the last complete record (torn tail excluded)
    uint16_t previewLen;
    char     preview[PREVIEW_LEN];
  };
  void scanLog(const char* name, int after, LogScan& out) const;
  // May evict other chats, so ConvoSummary references taken earlier are stale after it.
  void rotateIfNeeded(const ConvoKey& key);

  // Window management
  void loadWindow(const ConvoKey& key) const;
  void invalidateWindow(const ConvoKey& key);

  // Streaming helper: find byte offset+len of the nth live record
  bool findRecordOffset(const char* name, int targetIdx,
                        uint32_t& offOut, uint32_t& lenOut) const;
};

} // namespace mishmesh
