// mishmesh/core/MessageStore.cpp
#include "MessageStore.h"
#include "MsgCodec.h"
#include "PersistDebug.h"   // TEMP: unread-persistence instrumentation
namespace mishmesh {

ConvoKey directKey(const uint8_t* p)   { ConvoKey k; k.type = 0; memcpy(k.id, p, 6); return k; }
ConvoKey channelKey(uint8_t idx)       { ConvoKey k; k.type = 1; memset(k.id, 0, 6); k.id[0] = idx; return k; }

void MessageStore::reset() {
  _backend = nullptr;
  _index.reset();
  _seq = 0;
  _hasActive = false;
  _hasLastInbound = false;
  memset(_tracked, 0, sizeof(_tracked));
  _windowValid = false;
  _winCount = _winFirst = _winTotal = 0;
  _space = MsgSpacePolicy{ 0, 0, 0, 0 };
}

void MessageStore::begin(MsgLogBackend* b) {
  _backend = b;
  _index.reset();
  _seq = 0;
  _hasActive = _hasLastInbound = false;
  memset(_tracked, 0, sizeof(_tracked));
  _windowValid = false;
  _winCount = _winFirst = _winTotal = 0;
  if (b) {
    uint32_t n = b->loadIndex(_idxBuf, sizeof(_idxBuf));
    bool ok = n && _index.deserialize(_idxBuf, n);
    MM_PLOG("begin: loadIndex=%lu deserialize=%d", (unsigned long)n, ok ? 1 : 0);
    if (!ok) { rebuildIndex(); MM_PLOG("begin: REBUILT from logs"); }
    else reconcileIndex();
    // Logs written before the policy existed can have filled the partition.
    // Whole files only, and a bounded number: boot must not scale with the
    // backlog. The headroom is not enforced here, an append can restore that
    // by trimming where this could only delete a chat.
    for (int i = 0; i < BOOT_EVICT_MAX; i++) {
      if (_index.totalLogBytes() <= MSG_FLASH_BUDGET && b->freeBytes() >= _space.reserve) break;
      if (!evictOldest()) break;
      _seq++;
    }
    MM_PLOG("begin: convos=%d totalUnread=%u totalNotify=%u",
            _index.count(), (unsigned)totalUnread(), (unsigned)totalNotifyUnread());
  }
}

// ---- window management ----

void MessageStore::loadWindow(const ConvoKey& key) const {
  _windowKey   = key;
  _windowValid = false;
  _winCount    = 0;
  _winFirst    = 0;
  _winTotal    = 0;

  if (!_backend) { _windowValid = true; return; }
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  if (fileSize == 0) { _windowValid = true; return; }

  // Pass 1: scan the whole file counting live records and recording their offsets
  // so we know which tail records fit in WINDOW_BYTES.
  // We work in _recBuf-sized chunks to find record boundaries without a big buffer.
  // offsets[] stores the byte offset of each live record (we only need the tail ones).
  // We keep a rolling ring of the last PER_CHAT_CAP offsets.
  static const int MAX_LIVE = PER_CHAT_CAP; // can't exceed cap after rotation
  uint32_t liveOff[MAX_LIVE];   // byte offsets of last MAX_LIVE live records
  uint32_t liveSz[MAX_LIVE];    // sizes
  int liveHead = 0, liveUsed = 0;
  int totalLive = 0;

  uint32_t pos = 0;
  while (pos < fileSize) {
    // Read up to MAX_REC bytes so recSize() can dereference the full trailer
    // (KIND_INBOUND reads pathLen at REC_HDR+textLen+1, beyond REC_HDR bytes).
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf)) {
      liveOff[liveHead] = pos;
      liveSz[liveHead]  = sz;
      liveHead = (liveHead + 1) % MAX_LIVE;
      if (liveUsed < MAX_LIVE) liveUsed++;
      totalLive++;
    }
    pos += sz;
  }
  _winTotal = totalLive;

  // Find how many tail records fit in WINDOW_BYTES (scan backwards through liveOff ring)
  uint32_t arenaUsed = 0;
  int fitCount = 0;
  for (int i = 0; i < liveUsed; i++) {
    // Walk ring backwards: index of i-th-from-end
    int ri = (liveHead - 1 - i + MAX_LIVE) % MAX_LIVE;
    if (arenaUsed + liveSz[ri] > (uint32_t)WINDOW_BYTES) break;
    arenaUsed += liveSz[ri];
    fitCount++;
  }

  _winCount = fitCount;
  _winFirst = totalLive - fitCount;

  // Fill _arena: read those tail records in forward order
  uint32_t stale = staleBytesOf(key);
  uint32_t arenaPos = 0;
  for (int i = fitCount - 1; i >= 0; i--) {
    int ri = (liveHead - 1 - i + MAX_LIVE) % MAX_LIVE;
    uint32_t off = liveOff[ri];
    uint32_t sz  = liveSz[ri];
    _winOffs[fitCount - 1 - i] = (uint16_t)arenaPos;
    _backend->read(name, off, _arena + arenaPos, sz);
    settleStale(_arena + arenaPos, off, stale);
    arenaPos += sz;
  }

  _windowValid = true;
}

void MessageStore::invalidateWindow(const ConvoKey& key) {
  if (_windowValid && _windowKey.equals(key)) _windowValid = false;
}

// ---- streaming helper ----

bool MessageStore::findRecordOffset(const char* name, int targetIdx,
                                    uint32_t& offOut, uint32_t& lenOut) const {
  if (!_backend) return false;
  uint32_t fileSize = _backend->size(name);
  uint32_t pos = 0;
  int n = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf)) {
      if (n == targetIdx) { offOut = pos; lenOut = sz; return true; }
      n++;
    }
    pos += sz;
  }
  return false;
}

// ---- index rebuild ----

void MessageStore::scanLog(const char* name, int after, LogScan& out) const {
  out.liveCount = 0; out.inboundAfter = 0;
  out.maxTime = 0; out.validEnd = 0; out.previewLen = 0;
  if (!_backend) return;
  uint32_t fileSize = _backend->size(name);
  uint32_t pos = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;  // torn tail: record overruns the file
    if (!codec::recDead(_recBuf)) {
      if (out.liveCount >= after && codec::recKind(_recBuf) == KIND_INBOUND) out.inboundAfter++;
      out.liveCount++;
      uint32_t lt = codec::rd32(_recBuf + 12);
      uint32_t st = codec::rd32(_recBuf + 8);
      uint32_t t  = lt ? lt : st;
      if (t > out.maxTime) out.maxTime = t;
      uint16_t tlen = codec::recTextLen(_recBuf);
      if (tlen) {
        uint16_t cap = (uint16_t)(PREVIEW_LEN - 1);
        out.previewLen = tlen < cap ? tlen : cap;
        memcpy(out.preview, _recBuf + codec::REC_HDR, out.previewLen);
      }
    }
    pos += sz;
    out.validEnd = pos;
  }
}

void MessageStore::rebuildIndex() {
  _index.reset();
  if (!_backend) return;
  MsgLogInfo infos[MAX_CONVOS];
  int m = _backend->list(infos, MAX_CONVOS);
  for (int i = 0; i < m; i++) {
    ConvoKey k;
    // Bad filename -> stray file; remove it and move on.
    if (!codec::nameToKey(infos[i].name, k)) { _backend->remove(infos[i].name); continue; }
    uint32_t fileSize = _backend->size(infos[i].name);
    LogScan sc;
    scanLog(infos[i].name, 0, sc);
    // No live records -> nothing to index; remove the dead/empty file.
    // [note] Cleared chats (0-byte files) are also removed here and not preserved in the
    // conversation list after a rebuild - this is intentional; do not change this behavior.
    if (sc.liveCount == 0) { _backend->remove(infos[i].name); continue; }
    // Heal a torn tail: truncate to the last complete record boundary.
    // truncate() is buffer-free (no size limit), so this works for any file size.
    if (sc.validEnd < fileSize) _backend->truncate(infos[i].name, sc.validEnd);
    ConvoSummary& c = ensureSlot(k);
    c.count    = (uint16_t)sc.liveCount;
    c.lastTime = sc.maxTime;
    c.logBytes = sc.validEnd;  // valid-record bytes only (torn tail excluded)
    if (sc.previewLen) _index.setPreview(k, sc.preview, sc.previewLen);
  }
}

// Records reach flash the moment they are appended; the index blob is written on
// a debounce (see UITask::loop), so a reset inside that window leaves the blob
// short. messageCount() bounds every read, so a short count strands the newest
// records - they only resurface once later traffic pushes the count past them
// again, which is minutes on a busy channel. logBytes mirrors the file length
// exactly (append, rotate and delete all adjust both), so one size() stat per
// chat finds the drifted ones without reading them.
void MessageStore::reconcileIndex() {
  if (!_backend) return;
  MsgLogInfo infos[MAX_CONVOS];
  int m = _backend->list(infos, MAX_CONVOS);
  for (int i = 0; i < m; i++) {
    ConvoKey k;
    if (!codec::nameToKey(infos[i].name, k)) continue;   // stray file; rebuild sweeps these
    uint32_t fileSize = _backend->size(infos[i].name);
    int ci = _index.find(k);
    if (ci >= 0 && _index.logBytes(ci) == fileSize) continue;   // in step, leave it alone
    uint16_t known = ci >= 0 ? _index.rawCount(ci) : 0;
    LogScan sc;
    scanLog(infos[i].name, (int)known, sc);
    if (sc.validEnd < fileSize) _backend->truncate(infos[i].name, sc.validEnd);
    ConvoSummary& c = ensureSlot(k);
    // Anything past the persisted count landed after the last blob write, so it
    // was never seen. Our own sends among them are not unread.
    if (sc.liveCount > (int)known) c.unread = (uint16_t)(c.unread + sc.inboundAfter);
    c.count    = (uint16_t)sc.liveCount;
    c.logBytes = sc.validEnd;
    if (sc.maxTime > c.lastTime) c.lastTime = sc.maxTime;
    if (sc.previewLen) _index.setPreview(k, sc.preview, sc.previewLen);
    if (c.unread > c.count) c.unread = c.count;
    if (c.notifyUnread > c.unread) c.notifyUnread = c.unread;
    invalidateWindow(k);
  }
  // A slot whose log is gone entirely (reset between deleteConvo/clearConvo and
  // the blob write) is not in the listing above, so clamp it here - otherwise the
  // chat lists a message count nothing can be read for.
  for (int r = 0; r < _index.count(); r++) {
    ConvoSummary v;
    if (!_index.get(r, v)) continue;
    if (v.count == 0 && v.logBytes == 0) continue;
    char name[15]; codec::keyToName(v.key, name);
    if (_backend->size(name) != 0) continue;
    ConvoSummary& c = _index.ensure(v.key);
    c.count = 0; c.logBytes = 0; c.unread = 0; c.notifyUnread = 0;
    invalidateWindow(v.key);
  }
}

void MessageStore::saveIndex() {
  if (!_backend) return;
  uint32_t n = _index.serialize(_idxBuf, sizeof(_idxBuf));
  bool wrote = n && _backend->saveIndex(_idxBuf, n);
  MM_PLOG("saveIndex: serialize=%lu wrote=%d convos=%d totalUnread=%u",
          (unsigned long)n, wrote ? 1 : 0, _index.count(), (unsigned)totalUnread());
}

// ---- internal helpers ----

bool MessageStore::mustEvict(uint32_t need) const {
  uint32_t logs = _index.totalLogBytes() + need;
  if (logs > MSG_FLASH_BUDGET) return true;
  uint32_t free = _backend->freeBytes();
  if (free < need + _space.reserve) return true;
  return logs > _space.keep && free < need + _space.reserve + _space.headroom;
}

void MessageStore::evictChat(const ConvoKey& victim) {
  char vn[15]; codec::keyToName(victim, vn);
  _backend->remove(vn);
  invalidateWindow(victim);
  _index.dropByKey(victim);
}

bool MessageStore::evictOldest() {
  ConvoKey v;
  if (!_index.lruWithLog(nullptr, v)) return false;
  evictChat(v);
  return true;
}

void MessageStore::makeRoom(uint32_t bytes) {
  if (!_backend) return;
  while (_backend->freeBytes() < bytes + _space.reserve) {
    if (!evictOldest()) break;
    _seq++;
  }
}

bool MessageStore::ensureSpace(const ConvoKey& key, uint32_t need) {
  if (!_backend) return true;
  while (mustEvict(need)) {
    uint32_t own = _index.logBytes(_index.find(key));
    ConvoKey v;
    bool other = _index.lruWithLog(&key, v);
    // Over the global budget the least-recent other chat goes. Short of
    // partition space this chat trims itself instead when its log is at least
    // as large as that chat's, so a busy channel does not push out a quiet DM.
    bool overBudget = _index.totalLogBytes() + need > MSG_FLASH_BUDGET;
    bool trimOwn = own != 0 &&
                   (!other || (!overBudget && own >= _index.logBytes(_index.find(v))));
    if (trimOwn && dropOldest(key, ROTATE_DROP) == DROP_OK) continue;
    if (other) { evictChat(v); continue; }
    if (own == 0) return false;   // nothing left to give up
    // The trim could not be done. While the reserve is intact the append goes
    // ahead and the trim is left to a later one.
    if (!overBudget && _backend->freeBytes() >= need + _space.reserve) return true;
    // Otherwise empty the log: the message arriving now is worth more than the
    // ones it replaces.
    if (!emptyLog(key)) return false;
  }
  return true;
}

bool MessageStore::emptyLog(const ConvoKey& key) {
  char name[15]; codec::keyToName(key, name);
  if (!_backend->dropFront(name, _backend->size(name))) return false;
  ConvoSummary& c = _index.ensure(key);
  c.count = 0; c.logBytes = 0; c.staleBytes = 0; c.unread = 0; c.notifyUnread = 0;
  invalidateWindow(key);
  return true;
}

ConvoSummary& MessageStore::ensureSlot(const ConvoKey& key) {
  if (_index.count() >= MAX_CONVOS && _index.find(key) < 0) {
    ConvoKey victim;
    if (_index.evictLRU(victim) && _backend) {
      char name[15]; codec::keyToName(victim, name);
      _backend->remove(name);
    }
  }
  return _index.ensure(key);
}

MessageStore::DropResult MessageStore::dropOldest(const ConvoKey& key, int n) {
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t cut = 0;
  uint32_t pos = 0;
  int live = 0;
  while (pos < fileSize && live < n) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf)) live++;
    pos += sz;
    cut = pos;
  }
  if (cut == 0) return DROP_FAILED;
  // The backend drops the front by copying the tail to a new file. Running that
  // out of space wears the flash for nothing, and on LittleFS v1 leaves the
  // allocator refusing new files until the next write, so look first.
  uint32_t tail = fileSize - cut;
  if (_space.blockSize && tail &&
      _backend->freeBytes() < lfsFootprint(tail, _space.blockSize) + 2 * _space.blockSize)
    return DROP_NO_ROOM;
  // A failed drop leaves the log as it was, so the index must not move either
  // or it drifts away from the file.
  if (!_backend->dropFront(name, cut)) return DROP_FAILED;
  ConvoSummary& c = _index.ensure(key);
  c.count = (c.count >= (uint16_t)live) ? c.count - (uint16_t)live : 0;
  c.logBytes = (c.logBytes >= cut) ? c.logBytes - cut : 0;
  c.staleBytes = (c.staleBytes >= cut) ? c.staleBytes - cut : 0;
  if (c.unread > c.count) c.unread = c.count;
  if (c.notifyUnread > c.unread) c.notifyUnread = c.unread;
  invalidateWindow(key);
  return DROP_OK;
}

// Batch rotation: one dropFront rewrites the whole tail, so drop ROTATE_DROP
// records at a time and spread that cost over as many appends.
void MessageStore::rotateIfNeeded(const ConvoKey& key) {
  if (!_backend || _index.rawCount(_index.find(key)) < PER_CHAT_CAP) return;
  DropResult r = dropOldest(key, ROTATE_DROP);
  // Without a space policy, or with free space unknown, a failed rotation
  // leaves the log one record longer and is tried again on the next append.
  if (r == DROP_OK || !_space.blockSize || _backend->freeBytes() == MSG_FREE_UNKNOWN) return;
  // On a managed partition the log must not grow past the cap: the thread view
  // counts PER_CHAT_CAP messages from the oldest, so the newest would not show.
  // Other chats give up the room for the copy, least recent first.
  ConvoKey v;
  while (r == DROP_NO_ROOM && _index.lruWithLog(&key, v)) {
    evictChat(v);
    r = dropOldest(key, ROTATE_DROP);
  }
  if (r != DROP_OK) emptyLog(key);
}

// ---- capture ----

void MessageStore::appendInbound(const ConvoKey& key, const char* text, uint16_t textLen,
                                  uint32_t senderTime, uint32_t recvTime,
                                  int8_t snrx4, const uint8_t* path, uint8_t pathLen) {
  if (textLen > MAX_TEXT) textLen = MAX_TEXT;
  pathLen = clampPathLen(pathLen);
  uint8_t pathBytes = pathByteLen(pathLen);

  if (_backend) {
    uint32_t recLen = (uint32_t)(codec::REC_HDR + textLen + 2 + pathBytes);
    if (!ensureSpace(key, recLen)) return;
  }

  ensureSlot(key);
  if (_backend) rotateIfNeeded(key);
  ConvoSummary& c = _index.ensure(key);

  if (_backend) {
    uint8_t trailer[2 + MAX_PATH_BYTES];
    trailer[0] = (uint8_t)snrx4;
    trailer[1] = pathLen;
    if (pathBytes && path) memcpy(trailer + 2, path, pathBytes);
    int n = codec::writeRecord(_recBuf, KIND_INBOUND, key, text, textLen,
                               senderTime, recvTime, trailer, (uint8_t)(2 + pathBytes));
    char name[15]; codec::keyToName(key, name);
    if (!_backend->append(name, _recBuf, (uint32_t)n)) return;
    c.logBytes += (uint32_t)n;
    invalidateWindow(key);
  }

  c.count++;
  if (!(_hasActive && _active.equals(key))) c.unread++;
  int ci = _index.find(key);
  _index.touch(ci, recvTime ? recvTime : senderTime);
  _index.setPreview(key, text, textLen);
  _lastInbound = key; _hasLastInbound = true;
  _seq++;
}

void MessageStore::appendOutboundDM(const ConvoKey& key, const char* text, uint16_t textLen,
                                     uint32_t senderTime, uint32_t sendTime,
                                     uint32_t expectedAck, uint32_t sentMillis) {
  if (textLen > MAX_TEXT) textLen = MAX_TEXT;

  if (_backend) {
    uint32_t recLen = (uint32_t)(codec::REC_HDR + textLen + 3);
    if (!ensureSpace(key, recLen)) return;
  }

  ensureSlot(key);
  if (_backend) rotateIfNeeded(key);
  ConvoSummary& c = _index.ensure(key);

  if (_backend) {
    uint8_t trailer[3] = { ST_PENDING, 0, 0 };
    int n = codec::writeRecord(_recBuf, KIND_OUT_DM, key, text, textLen,
                               senderTime, sendTime, trailer, 3);
    char name[15]; codec::keyToName(key, name);
    if (!_backend->append(name, _recBuf, (uint32_t)n)) return;
    c.logBytes += (uint32_t)n;
    invalidateWindow(key);
  }

  c.count++;
  int ci = _index.find(key);
  _index.touch(ci, sendTime);
  _index.setPreview(key, text, textLen);
  Tracked* t = openTracked(key, senderTime, KIND_OUT_DM);
  t->expectedAck = expectedAck; (void)sentMillis;
  _seq++;
}

void MessageStore::appendOutboundChannel(const ConvoKey& key, const char* text, uint16_t textLen,
                                          uint32_t senderTime, uint32_t sendTime) {
  if (textLen > MAX_TEXT) textLen = MAX_TEXT;

  if (_backend) {
    uint32_t recLen = (uint32_t)(codec::REC_HDR + textLen + 2);
    if (!ensureSpace(key, recLen)) return;
  }

  ensureSlot(key);
  if (_backend) rotateIfNeeded(key);
  ConvoSummary& c = _index.ensure(key);

  if (_backend) {
    uint8_t trailer[2] = { ST_PENDING, 0 };
    int n = codec::writeRecord(_recBuf, KIND_OUT_CHAN, key, text, textLen,
                               senderTime, sendTime, trailer, 2);
    char name[15]; codec::keyToName(key, name);
    if (!_backend->append(name, _recBuf, (uint32_t)n)) return;
    c.logBytes += (uint32_t)n;
    invalidateWindow(key);
  }

  c.count++;
  int ci = _index.find(key);
  _index.touch(ci, sendTime);
  _index.setPreview(key, text, textLen);
  openTracked(key, senderTime, KIND_OUT_CHAN);
  _seq++;
}

void MessageStore::markDelivered(uint32_t expectedAck, uint16_t tripTimeMs) {
  for (int i = 0; i < MAX_TRACKED; i++) {
    if (!_tracked[i].used || _tracked[i].kind != KIND_OUT_DM) continue;
    if (_tracked[i].expectedAck != expectedAck) continue;
    if (!_backend) { _seq++; return; }
    char name[15]; codec::keyToName(_tracked[i].key, name);
    // Find the matching record's byte offset using senderTime
    uint32_t fileSize = _backend->size(name);
    uint32_t pos = 0;
    while (pos < fileSize) {
      uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
      if (got < (uint32_t)codec::REC_HDR) break;
      uint32_t sz = (uint32_t)codec::recSize(_recBuf);
      if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
      if (pos + sz > fileSize) break;
      if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
        ConvoKey k; codec::rdKey(_recBuf, k);
        if (k.equals(_tracked[i].key) && codec::rd32(_recBuf + 8) == _tracked[i].senderTime) {
          uint16_t textLen = codec::recTextLen(_recBuf);
          uint32_t trailerOff = pos + (uint32_t)codec::REC_HDR + textLen;
          uint8_t patch[3] = { ST_DELIVERED, (uint8_t)(tripTimeMs & 0xFF), (uint8_t)(tripTimeMs >> 8) };
          _backend->patch(name, trailerOff, patch, 3);
          invalidateWindow(_tracked[i].key);
          _seq++; return;
        }
      }
      pos += sz;
    }
    return;
  }
}

void MessageStore::markFailed(const ConvoKey& key, uint32_t senderTime) {
  if (!_backend) return;
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t pos = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
      ConvoKey k; codec::rdKey(_recBuf, k);
      if (k.equals(key) && codec::rd32(_recBuf + 8) == senderTime) {
        uint16_t textLen = codec::recTextLen(_recBuf);
        const uint8_t* trailerInBuf = _recBuf + codec::REC_HDR + textLen;
        if (trailerInBuf[0] == ST_PENDING) {
          uint32_t trailerOff = pos + (uint32_t)codec::REC_HDR + textLen;
          uint8_t patch[1] = { ST_FAILED };
          _backend->patch(name, trailerOff, patch, 1);
          invalidateWindow(key);
          _seq++;
        }
        return;
      }
    }
    pos += sz;
  }
}

void MessageStore::updateExpectedAck(const ConvoKey& key, uint32_t senderTime, uint32_t newAck) {
  Tracked* t = findTracked(key, senderTime);
  if (!t) t = openTracked(key, senderTime, KIND_OUT_DM);
  if (t) t->expectedAck = newAck;
}

void MessageStore::addRepeat(const ConvoKey& key, uint32_t senderTime,
                              int8_t snrx4, const uint8_t* path, uint8_t pathLen) {
  Tracked* t = findTracked(key, senderTime);
  if (!t || t->kind != KIND_OUT_CHAN) return;
  pathLen = clampPathLen(pathLen);
  uint8_t pathBytes = pathByteLen(pathLen);
  if (t->rptCount < MAX_REPEATS) {
    RepeatRec& rr = t->repeats[t->rptCount];
    rr.snrx4 = snrx4; rr.pathLen = pathLen; rr.hops = pathHopCount(pathLen);
    if (pathBytes && path) memcpy(t->rptStore[t->rptCount], path, pathBytes);
    rr.path = t->rptStore[t->rptCount];
    t->rptCount++;
  }
  if (!_backend) { _seq++; return; }
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t pos = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_CHAN) {
      ConvoKey k; codec::rdKey(_recBuf, k);
      if (k.equals(key) && codec::rd32(_recBuf + 8) == senderTime) {
        uint16_t textLen = codec::recTextLen(_recBuf);
        uint32_t trailerOff = pos + (uint32_t)codec::REC_HDR + textLen;
        const uint8_t* trailerInBuf = _recBuf + codec::REC_HDR + textLen;
        uint8_t heard = trailerInBuf[1] < 255 ? trailerInBuf[1] + 1 : 255;
        uint8_t patch[2] = { ST_SENT, heard };
        _backend->patch(name, trailerOff, patch, 2);
        invalidateWindow(key);
        _seq++; return;
      }
    }
    pos += sz;
  }
  _seq++;
}

// ---- queries ----

int MessageStore::messageCount(const ConvoKey& key) const {
  int ci = _index.find(key);
  return ci < 0 ? 0 : (int)_index.rawCount(ci);
}

uint32_t MessageStore::staleBytesOf(const ConvoKey& key) const {
  return _index.staleBytes(_index.find(key));
}

void MessageStore::settleStale(uint8_t* r, uint32_t off, uint32_t staleBytes) {
  if (off >= staleBytes || codec::recKind(r) != KIND_OUT_DM) return;
  uint8_t* status = r + codec::REC_HDR + codec::recTextLen(r);
  if (*status == ST_PENDING) *status = ST_FAILED;
}

void MessageStore::decodeRecord(const uint8_t* r, const ConvoKey& key, MsgRecord& out) const {
  out.key  = key; out.kind = codec::recKind(r);
  out.senderTime = codec::rd32(r + 8); out.localTime = codec::rd32(r + 12);
  out.textLen = codec::recTextLen(r); out.text = (const char*)(r + codec::REC_HDR);
  out.snrx4 = 0; out.hops = 0; out.path = nullptr; out.pathLen = 0;
  out.status = ST_PENDING; out.tripTimeMs = 0; out.heardCount = 0;
  const uint8_t* t = r + codec::REC_HDR + out.textLen;
  if (out.kind == KIND_INBOUND) {
    out.snrx4 = (int8_t)t[0]; out.pathLen = t[1]; out.hops = pathHopCount(t[1]);
    out.path = t + 2;
  } else if (out.kind == KIND_OUT_DM) {
    out.status = t[0]; memcpy(&out.tripTimeMs, t + 1, 2);
  } else {
    out.status = t[0]; out.heardCount = t[1];
    // heardCount is maintained in flash by addRepeat - no _tracked overlay needed
  }
}

void MessageStore::forEachMessage(const ConvoKey& key,
                                  void (*cb)(void*, int, const MsgRecord&), void* ctx) const {
  if (!_backend || !cb) return;
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t stale = staleBytesOf(key);
  uint32_t pos = 0;
  int idx = 0;
  MsgRecord out;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;                 // torn tail
    if (!codec::recDead(_recBuf)) {
      ConvoKey k; codec::rdKey(_recBuf, k);
      if (k.equals(key)) {
        settleStale(_recBuf, pos, stale);
        decodeRecord(_recBuf, key, out);            // out.text points into _recBuf
        cb(ctx, idx, out);                          // cb must consume before we read again
        idx++;
      }
    }
    pos += sz;
  }
}

bool MessageStore::getMessage(const ConvoKey& key, int index, MsgRecord& out) const {
  if (!_backend) return false;

  // Ensure window is loaded for this key
  if (!_windowValid || !_windowKey.equals(key)) loadWindow(key);

  if (index >= _winFirst) {
    // In window: zero-copy from _arena
    int wi = index - _winFirst;
    if (wi < _winCount) {
      decodeRecord(_arena + _winOffs[wi], key, out);
      return true;
    }
  }

  // Page: stream to the index-th live record
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t stale = staleBytesOf(key);
  uint32_t pos = 0;
  int n = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf)) {
      ConvoKey k; codec::rdKey(_recBuf, k);
      if (k.equals(key)) {
        if (n == index) {
          settleStale(_recBuf, pos, stale);
          decodeRecord(_recBuf, key, out);
          return true;
        }
        n++;
      }
    }
    pos += sz;
  }
  return false;
}

int  MessageStore::convoCount() const { return _index.count(); }

bool MessageStore::getConvo(int index, ConvoSummary& out) const {
  return _index.get(index, out);
}

uint16_t MessageStore::totalUnread() const       { return _index.totalUnread(); }
uint16_t MessageStore::totalNotifyUnread() const { return _index.totalNotifyUnread(); }

void MessageStore::setActiveConvo(const ConvoKey& key) {
  _active = key; _hasActive = true;
  int ci = _index.find(key);
  if (ci >= 0) {
    ConvoSummary& c = _index.ensure(key);
    if (c.unread || c.notifyUnread) { c.unread = 0; c.notifyUnread = 0; _seq++; }
  }
}
void MessageStore::clearActiveConvo() { _hasActive = false; }
bool MessageStore::activeConvo(ConvoKey& out) const {
  if (!_hasActive) return false; out = _active; return true;
}
bool MessageStore::lastInbound(ConvoKey& out) const {
  if (!_hasLastInbound) return false; out = _lastInbound; return true;
}

int MessageStore::repeatCount(const ConvoKey& key, int msgIndex) const {
  MsgRecord r; if (!getMessage(key, msgIndex, r)) return 0;
  if (r.kind != KIND_OUT_CHAN) return 0;
  for (int i = 0; i < MAX_TRACKED; i++)
    if (_tracked[i].used && _tracked[i].kind == KIND_OUT_CHAN &&
        _tracked[i].senderTime == r.senderTime && _tracked[i].key.equals(key))
      return _tracked[i].rptCount;
  return 0;
}
bool MessageStore::getRepeat(const ConvoKey& key, int msgIndex, int rIdx, RepeatRec& out) const {
  MsgRecord r; if (!getMessage(key, msgIndex, r)) return false;
  for (int i = 0; i < MAX_TRACKED; i++)
    if (_tracked[i].used && _tracked[i].kind == KIND_OUT_CHAN &&
        _tracked[i].senderTime == r.senderTime && _tracked[i].key.equals(key)) {
      if (rIdx < 0 || rIdx >= _tracked[i].rptCount) return false;
      out = _tracked[i].repeats[rIdx]; return true;
    }
  return false;
}

int MessageStore::pendingDMCount() const {
  if (!_backend) return 0;
  int total = 0;
  int n = _index.count();
  for (int ci = 0; ci < n; ci++) {
    ConvoSummary cs; if (!_index.get(ci, cs)) continue;
    char name[15]; codec::keyToName(cs.key, name);
    uint32_t fileSize = _backend->size(name);
    uint32_t pos = 0;
    while (pos < fileSize) {
      uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
      if (got < (uint32_t)codec::REC_HDR) break;
      uint32_t sz = (uint32_t)codec::recSize(_recBuf);
      if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
      if (pos + sz > fileSize) break;
      if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
        const uint8_t* trailer = _recBuf + codec::REC_HDR + codec::recTextLen(_recBuf);
        if (trailer[0] == ST_PENDING && pos >= cs.staleBytes) total++;
      }
      pos += sz;
    }
  }
  return total;
}

bool MessageStore::getPendingDM(int index, ConvoKey& outKey, uint32_t& outSenderTime) const {
  if (!_backend) return false;
  int n = 0, count = _index.count();
  for (int ci = 0; ci < count; ci++) {
    ConvoSummary cs; if (!_index.get(ci, cs)) continue;
    char name[15]; codec::keyToName(cs.key, name);
    uint32_t fileSize = _backend->size(name);
    uint32_t pos = 0;
    while (pos < fileSize) {
      uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
      if (got < (uint32_t)codec::REC_HDR) break;
      uint32_t sz = (uint32_t)codec::recSize(_recBuf);
      if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
      if (pos + sz > fileSize) break;
      if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
        const uint8_t* trailer = _recBuf + codec::REC_HDR + codec::recTextLen(_recBuf);
        if (trailer[0] == ST_PENDING && pos >= cs.staleBytes) {
          if (n == index) {
            codec::rdKey(_recBuf, outKey); outSenderTime = codec::rd32(_recBuf + 8); return true;
          }
          n++;
        }
      }
      pos += sz;
    }
  }
  return false;
}

// Report which of the given outbound DMs are still awaiting delivery. One pass
// per distinct chat log, so the auto-retry tick costs the same as the old
// collect-all sweep without its cap: the caller asks about the messages IT is
// tracking, and no message can be silently omitted (an omission would read as
// "delivered" and reset the retry state).
void MessageStore::checkPendingDMs(const ConvoKey* keys, const uint32_t* times,
                                   bool* stillPending, int n) const {
  for (int i = 0; i < n; i++) stillPending[i] = false;
  if (!_backend) return;
  for (int i = 0; i < n; i++) {
    if (keys[i].type != 0) continue;             // only DM logs hold KIND_OUT_DM
    bool walked = false;
    for (int p = 0; p < i; p++) if (keys[p].equals(keys[i])) { walked = true; break; }
    if (walked) continue;                        // this log was covered by an earlier entry
    char name[15]; codec::keyToName(keys[i], name);
    uint32_t fileSize = _backend->size(name);
    uint32_t stale = staleBytesOf(keys[i]);
    uint32_t pos = 0;
    while (pos < fileSize) {
      uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
      if (got < (uint32_t)codec::REC_HDR) break;
      uint32_t sz = (uint32_t)codec::recSize(_recBuf);
      if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
      if (pos + sz > fileSize) break;
      if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
        const uint8_t* trailer = _recBuf + codec::REC_HDR + codec::recTextLen(_recBuf);
        if (trailer[0] == ST_PENDING && pos >= stale) {
          ConvoKey rk; codec::rdKey(_recBuf, rk);
          uint32_t st = codec::rd32(_recBuf + 8);
          for (int j = i; j < n; j++)
            if (times[j] == st && keys[j].equals(rk)) stillPending[j] = true;
        }
      }
      pos += sz;
    }
  }
}

// An outbound DM left pending by a previous session can never resolve: the ACK
// tables are RAM only. The log is copy-on-write, so its status byte is not
// patched; readers settle any pending record below the mark set here.
void MessageStore::failStalePendingDMs() {
  _index.markDirectLogsStale();
  _windowValid = false;
}

int MessageStore::getDMText(const ConvoKey& key, uint32_t senderTime, char* buf, int cap) const {
  if (!buf || cap <= 0 || !_backend) return 0;
  buf[0] = 0;
  char name[15]; codec::keyToName(key, name);
  uint32_t fileSize = _backend->size(name);
  uint32_t pos = 0;
  while (pos < fileSize) {
    uint32_t got = _backend->read(name, pos, _recBuf, (uint32_t)codec::MAX_REC);
    if (got < (uint32_t)codec::REC_HDR) break;
    uint32_t sz = (uint32_t)codec::recSize(_recBuf);
    if (sz == 0 || sz > (uint32_t)codec::MAX_REC) break;
    if (pos + sz > fileSize) break;
    if (!codec::recDead(_recBuf) && codec::recKind(_recBuf) == KIND_OUT_DM) {
      ConvoKey k; codec::rdKey(_recBuf, k);
      if (k.equals(key) && codec::rd32(_recBuf + 8) == senderTime) {
        uint16_t len = codec::recTextLen(_recBuf);
        if (len > (uint16_t)(cap - 1)) len = (uint16_t)(cap - 1);
        memcpy(buf, _recBuf + codec::REC_HDR, len); buf[len] = 0;
        return len;
      }
    }
    pos += sz;
  }
  return 0;
}

void MessageStore::deleteMessage(const ConvoKey& key, int index) {
  int ci = _index.find(key);
  if (ci < 0) return;
  if (!_backend) {
    ConvoSummary& c = _index.ensure(key);
    if (c.count > 0) { c.count--; _seq++; }
    return;
  }
  char name[15]; codec::keyToName(key, name);
  uint32_t offOut = 0, lenOut = 0;
  if (!findRecordOffset(name, index, offOut, lenOut)) return;
  // Same rule as rotation: a failed removal leaves the log whole, so the index stays put.
  if (!_backend->removeRange(name, offOut, lenOut)) return;
  ConvoSummary& c = _index.ensure(key);
  if (c.count > 0) c.count--;
  c.logBytes = (c.logBytes >= lenOut) ? c.logBytes - lenOut : 0;
  if (offOut < c.staleBytes) c.staleBytes = (c.staleBytes >= lenOut) ? c.staleBytes - lenOut : 0;
  invalidateWindow(key);
  _seq++;
}

void MessageStore::clearConvo(const ConvoKey& key) {
  int ci = _index.find(key);
  if (ci < 0) return;
  if (_backend) {
    char name[15]; codec::keyToName(key, name);
    _backend->rewrite(name, _recBuf, 0);   // empty file; _recBuf is valid pointer with len=0
  }
  invalidateWindow(key);
  ConvoSummary& c = _index.ensure(key);
  c.count = 0; c.logBytes = 0; c.unread = 0; c.notifyUnread = 0;
  c.staleBytes = 0;
  _seq++;
}

void MessageStore::deleteConvo(const ConvoKey& key) {
  if (_backend) {
    char name[15]; codec::keyToName(key, name);
    _backend->remove(name);
  }
  invalidateWindow(key);
  _index.dropByKey(key);
  _seq++;
}

void MessageStore::markUnread(const ConvoKey& key) {
  int ci = _index.find(key);
  if (ci < 0) return;
  ConvoSummary& c = _index.ensure(key);
  if (c.unread) return;
  c.unread = 1; _seq++;
}

void MessageStore::markAllRead() {
  if (_index.markAllRead()) _seq++;
}

void MessageStore::markNotifiable(const ConvoKey& key) {
  int ci = _index.find(key);
  if (ci < 0) return;
  if (_hasActive && _active.equals(key)) return;
  ConvoSummary& c = _index.ensure(key);
  c.notifyUnread++; _seq++;
}

void MessageStore::ensureChannel(uint8_t channelIdx) {
  ConvoKey k = channelKey(channelIdx);
  if (_index.find(k) >= 0) return;
  ensureSlot(k);
  _seq++;
}

// ---- tracked table ----

MessageStore::Tracked* MessageStore::openTracked(const ConvoKey& key, uint32_t senderTime, uint8_t kind) {
  int slot = -1;
  for (int i = 0; i < MAX_TRACKED; i++) if (!_tracked[i].used) { slot = i; break; }
  if (slot < 0) {
    memmove(&_tracked[0], &_tracked[1], sizeof(Tracked) * (MAX_TRACKED - 1));
    for (int i = 0; i < MAX_TRACKED - 1; i++) {
      if (!_tracked[i].used) continue;
      for (int j = 0; j < _tracked[i].rptCount; j++)
        _tracked[i].repeats[j].path = _tracked[i].rptStore[j];
    }
    slot = MAX_TRACKED - 1;
  }
  Tracked& t = _tracked[slot];
  memset(&t, 0, sizeof(Tracked));
  t.used = true; t.key = key; t.senderTime = senderTime; t.kind = kind;
  return &t;
}

MessageStore::Tracked* MessageStore::findTracked(const ConvoKey& key, uint32_t senderTime) {
  for (int i = 0; i < MAX_TRACKED; i++)
    if (_tracked[i].used && _tracked[i].senderTime == senderTime && _tracked[i].key.equals(key))
      return &_tracked[i];
  return nullptr;
}

} // namespace mishmesh
