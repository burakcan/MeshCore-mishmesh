#pragma once

#include <mishmesh/core/ContactsService.h>
#include <cstring>
#include <vector>

// In-memory ContactsService for host tests. Holds a small set of fake contacts
// per kind and records action calls.
class FakeContactsService : public mishmesh::ContactsService {
public:
  struct Row { std::string name; uint8_t pubkey[mishmesh::PUBKEY_LEN]={0}; bool favourite=false; bool hasPath=true;
               uint32_t lastAdvert=0; uint32_t heardAt=0;
               bool hasLocation=false; int32_t gpsLat=0, gpsLon=0; uint8_t type=1; uint8_t telemPerms=0;
               bool hasPathBytes=false; uint8_t pathEncoded=0; uint8_t pathBytes[mishmesh::PATH_MAX_BYTES]={0}; };
  std::vector<Row> chats, repeaters, rooms, sensors, discovered, recent;
  bool hasSelfLoc=false; int32_t selfLat=0, selfLon=0;

  mishmesh::AutoAddConfig cfg{true,false,false,false,false,false,3,false};  // autoAddAll, 4 kinds, overwrite, maxHops, notifyWhenFull
  uint32_t telemSeq = 0;
  mishmesh::TelemetryView telem{};

  // login simulation
  bool     loggedIn = false;       // isLoggedIn() short-circuit
  bool     loginOk = false;        // loginResult() outcome
  bool     loginAdmin = false;
  uint8_t  loginPerms = 0;
  uint32_t loginSeqVal = 0;
  std::string lastLogin, lastLoginPw;

  // cli simulation
  uint32_t cliSeqVal = 0;
  bool     cliOk = false;
  std::string cliResp;
  std::string lastCli;
  uint8_t  cliPub[6] = {0};
  void simulateCliReply(const uint8_t* pk, const char* text) {
    memcpy(cliPub, pk, 6); cliResp = text ? text : ""; cliOk = true; cliSeqVal++;
  }

  // status simulation
  uint32_t statusSeqVal = 0;
  mishmesh::RepeaterStatusView statusView{};
  uint8_t  statusPub[6] = {0};
  uint32_t loginClockVal = 0;
  std::string lastStatusReq;
  void simulateStatus(const uint8_t* pk, const mishmesh::RepeaterStatusView& v) {
    memcpy(statusPub, pk, 6); statusView = v; statusView.valid = true; statusSeqVal++;
  }

  // acl simulation
  uint32_t aclSeqVal = 0;
  mishmesh::AccessListView aclView{};
  uint8_t  aclPub[6] = {0};
  std::string lastAclReq;
  void simulateAccessList(const uint8_t* pk, const mishmesh::AccessListView& v) {
    memcpy(aclPub, pk, 6); aclView = v; aclView.valid = true; aclSeqVal++;
  }

  // discover simulation
  uint8_t  lastDiscoverMask = 0;
  int      discoverStartCalls = 0;
  bool     discoverScan = false;
  uint32_t discoverSeqVal = 0;
  struct DiscRes { uint8_t pubkey[mishmesh::PUBKEY_LEN] = {0}; uint8_t type = 0; int8_t snrX4 = 0; };
  std::vector<DiscRes> discoverResults;
  void simulateDiscoverResult(const uint8_t* pk6, uint8_t type, int8_t snrX4) {
    DiscRes r; memcpy(r.pubkey, pk6, 6); r.type = type; r.snrX4 = snrX4;
    discoverResults.push_back(r); discoverSeqVal++;
  }

  // Action log
  std::vector<std::string> calls;
  std::string lastDeleted, lastTelemetryReq, lastResetPath, lastCleared, lastPing;
  uint32_t pingSeqVal = 0;
  mishmesh::PingView pingResult{false, 0};

  const std::vector<Row>& list(mishmesh::ContactKind k) const {
    switch (k) {
      case mishmesh::ContactKind::Chat: return chats;
      case mishmesh::ContactKind::Repeater: return repeaters;
      case mishmesh::ContactKind::Room: return rooms;
      default: return sensors;
    }
  }
  static std::string keyStr(const uint8_t* pk) { return std::string((const char*)pk, 6); }

  int countByKind(mishmesh::ContactKind k) const override { return (int)list(k).size(); }
  bool getByKind(mishmesh::ContactKind k, int i, mishmesh::ContactView& out) const override {
    const auto& l = list(k);
    if (i < 0 || i >= (int)l.size()) return false;
    const Row& r = l[i];
    out.name = r.name.c_str(); out.type = (uint8_t)k; out.isFavourite = r.favourite;
    out.hasPath = r.hasPath; out.hops = r.hasPath ? 1 : 0; out.lastAdvert = r.lastAdvert; out.pubKey = r.pubkey;
    out.hasLocation = r.hasLocation; out.gpsLat = r.gpsLat; out.gpsLon = r.gpsLon;
    return true;
  }
  int countFavourites() const override {
    int n = 0;
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (const Row& r : *l) if (r.favourite) n++;
    return n;
  }
  bool getFavourite(int index, mishmesh::ContactView& out) const override {
    int seen = 0;
    const mishmesh::ContactKind kinds[4] = {mishmesh::ContactKind::Chat, mishmesh::ContactKind::Repeater,
                                            mishmesh::ContactKind::Room, mishmesh::ContactKind::Sensor};
    for (mishmesh::ContactKind k : kinds) {
      const auto& l = list(k);
      for (int i = 0; i < (int)l.size(); i++) {
        if (!l[i].favourite) continue;
        if (seen == index) return getByKind(k, i, out);
        seen++;
      }
    }
    return false;
  }
  bool setFavourite(const uint8_t* pk, bool fav) override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (Row& r : *const_cast<std::vector<Row>*>(l))
        if (keyStr(r.pubkey) == keyStr(pk)) { r.favourite = fav; calls.push_back("setfav"); return true; }
    return false;
  }
  std::string lastRenamed;   // pubkey of the last renamed contact
  bool renameContact(const uint8_t* pk, const char* name) override {
    if (!name || !name[0]) return false;
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (Row& r : *const_cast<std::vector<Row>*>(l))
        if (keyStr(r.pubkey) == keyStr(pk)) { r.name = name; lastRenamed = keyStr(pk); calls.push_back("rename"); return true; }
    return false;
  }
  uint8_t getTelemetryPerms(const uint8_t* pk) const override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (const Row& r : *l) if (keyStr(r.pubkey) == keyStr(pk)) return r.telemPerms;
    return 0;
  }
  bool setTelemetryPerm(const uint8_t* pk, uint8_t mask, bool on) override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (Row& r : *const_cast<std::vector<Row>*>(l))
        if (keyStr(r.pubkey) == keyStr(pk)) {
          if (on) r.telemPerms |= mask; else r.telemPerms &= ~mask;
          calls.push_back("setperm");
          return true;
        }
    return false;
  }
  std::string lastPathSet;
  bool getPath(const uint8_t* pk, uint8_t* out, uint8_t& len) const override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (const Row& r : *l) if (keyStr(r.pubkey) == keyStr(pk)) {
        if (!r.hasPathBytes) return false;
        len = r.pathEncoded; memcpy(out, r.pathBytes, mishmesh::PATH_MAX_BYTES); return true;
      }
    return false;
  }
  bool setPath(const uint8_t* pk, const uint8_t* path, uint8_t len) override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (Row& r : *const_cast<std::vector<Row>*>(l))
        if (keyStr(r.pubkey) == keyStr(pk)) {
          calls.push_back("setpath"); lastPathSet = keyStr(pk);
          uint8_t hops = len & 63;
          if (hops == 0) { r.hasPathBytes = false; r.pathEncoded = 0; }
          else {
            r.hasPathBytes = true; r.pathEncoded = len;
            memcpy(r.pathBytes, path, (size_t)hops * ((len >> 6) + 1));
          }
          return true;
        }
    return false;
  }
  // Raw table = chats ++ repeaters ++ rooms ++ sensors, matching the order
  // getByKind/getFavourite enumerate, so the list cache sees the same ordering.
  int contactCount() const override {
    return (int)(chats.size() + repeaters.size() + rooms.size() + sensors.size());
  }
  bool contactAt(int idx, mishmesh::ContactView& out) const override {
    const mishmesh::ContactKind kinds[4] = {mishmesh::ContactKind::Chat, mishmesh::ContactKind::Repeater,
                                            mishmesh::ContactKind::Room, mishmesh::ContactKind::Sensor};
    for (mishmesh::ContactKind k : kinds) {
      int sz = (int)list(k).size();
      if (idx < sz) return getByKind(k, idx, out);
      idx -= sz;
    }
    return false;
  }
  uint32_t contactsSeq() const override {   // mirrors the adapter's fingerprint
    uint32_t h = 2166136261u;
    const mishmesh::ContactKind kinds[4] = {mishmesh::ContactKind::Chat, mishmesh::ContactKind::Repeater,
                                            mishmesh::ContactKind::Room, mishmesh::ContactKind::Sensor};
    h = (h ^ (uint32_t)contactCount()) * 16777619u;
    for (mishmesh::ContactKind k : kinds)
      for (const Row& r : list(k)) {
        for (char ch : r.name) h = (h ^ (uint8_t)ch) * 16777619u;
        h = (h ^ (uint8_t)k) * 16777619u;
        h = (h ^ (r.favourite ? 1u : 0u)) * 16777619u;
        h = (h ^ r.pubkey[0]) * 16777619u;
      }
    return h;
  }
  int countDiscovered() const override { return (int)discovered.size(); }
  bool getDiscovered(int index, mishmesh::ContactView& out) const override {
    if (index < 0 || index >= (int)discovered.size()) return false;
    const Row& r = discovered[index];
    out.name = r.name.c_str(); out.type = r.type; out.isFavourite = false;
    out.hasPath = r.hasPath; out.hops = r.hasPath ? 1 : 0; out.lastAdvert = r.lastAdvert; out.pubKey = r.pubkey;
    out.hasLocation = r.hasLocation; out.gpsLat = r.gpsLat; out.gpsLon = r.gpsLon;
    return true;
  }
  bool addDiscovered(const uint8_t* pk) override {
    for (size_t i = 0; i < discovered.size(); i++) {
      if (keyStr(discovered[i].pubkey) != keyStr(pk)) continue;
      Row r = discovered[i];
      discovered.erase(discovered.begin() + i);
      switch ((mishmesh::ContactKind)r.type) {
        case mishmesh::ContactKind::Repeater: repeaters.push_back(r); break;
        case mishmesh::ContactKind::Room:     rooms.push_back(r); break;
        case mishmesh::ContactKind::Sensor:   sensors.push_back(r); break;
        default:                              chats.push_back(r); break;
      }
      calls.push_back("adddiscovered");
      return true;
    }
    return false;
  }
  bool selfLocation(int32_t& lat, int32_t& lon) const override { lat = selfLat; lon = selfLon; return hasSelfLoc; }
  bool requestTelemetry(const uint8_t* pk) override { calls.push_back("telem"); lastTelemetryReq = keyStr(pk); return true; }
  bool resetPath(const uint8_t* pk) override { calls.push_back("resetpath"); lastResetPath = keyStr(pk); return true; }
  bool clearConversation(const uint8_t* pk) override { calls.push_back("clear"); lastCleared = keyStr(pk); return true; }
  bool deleteContact(const uint8_t* pk) override { calls.push_back("delete"); lastDeleted = keyStr(pk); return true; }
  uint32_t telemetrySeq() const override { return telemSeq; }
  bool latestTelemetry(const uint8_t*, mishmesh::TelemetryView& out) const override { out = telem; return telem.valid; }
  bool ping(const uint8_t* pk) override { calls.push_back("ping"); lastPing = keyStr(pk); return true; }
  uint32_t pingSeq() const override { return pingSeqVal; }
  bool latestPing(const uint8_t*, mishmesh::PingView& out) const override { out = pingResult; return true; }
  bool login(const uint8_t* pk, const char* pw) override {
    calls.push_back("login"); lastLogin = keyStr(pk); lastLoginPw = pw; return true;
  }
  uint32_t loginSeq() const override { return loginSeqVal; }
  bool loginResult(const uint8_t* pk, bool& ok, bool& isAdmin, uint8_t& perms) const override {
    (void)pk; ok = loginOk; isAdmin = loginAdmin; perms = loginPerms; return true;
  }
  bool isLoggedIn(const uint8_t* pk) const override { (void)pk; return loggedIn; }
  bool sendCliCommand(const uint8_t* pk, const char* cmd) override {
    calls.push_back("cli"); memcpy(cliPub, pk, 6); lastCli = cmd ? cmd : ""; return true;
  }
  uint32_t cliSeq() const override { return cliSeqVal; }
  bool cliResult(const uint8_t* pk, uint32_t afterSeq, bool& ok, const char*& response) const override {
    if (memcmp(cliPub, pk, 6) != 0) return false;
    if (cliSeqVal <= afterSeq) return false;      // not newer than when the request fired
    ok = cliOk; response = cliResp.c_str(); return true;
  }
  bool requestStatus(const uint8_t* pk) override {
    calls.push_back("reqstatus"); lastStatusReq = keyStr(pk); return true;
  }
  uint32_t statusSeq() const override { return statusSeqVal; }
  bool latestStatus(const uint8_t* pk, mishmesh::RepeaterStatusView& out) const override {
    if (memcmp(statusPub, pk, 6) != 0) return false;
    out = statusView; return out.valid;
  }
  uint32_t loginClock(const uint8_t* pk) const override { (void)pk; return loginClockVal; }
  bool requestAccessList(const uint8_t* pk) override { calls.push_back("acl"); lastAclReq = keyStr(pk); return true; }
  uint32_t accessListSeq() const override { return aclSeqVal; }
  bool latestAccessList(const uint8_t* pk, mishmesh::AccessListView& out) const override {
    if (memcmp(aclPub, pk, 6) != 0) return false;
    out = aclView; return out.valid;
  }
  bool startNodeDiscover(uint8_t mask) override {
    lastDiscoverMask = mask; discoverStartCalls++; discoverScan = true; calls.push_back("discover"); return true;
  }
  uint32_t discoverSeq() const override { return discoverSeqVal; }
  bool discoverScanning() const override { return discoverScan; }
  int discoverResultCount() const override { return (int)discoverResults.size(); }
  bool getDiscoverResult(int i, mishmesh::ContactsService::DiscoverResultView& out) const override {
    if (i < 0 || i >= (int)discoverResults.size()) return false;
    out.pubKey = discoverResults[i].pubkey; out.type = discoverResults[i].type; out.snrX4 = discoverResults[i].snrX4;
    return true;
  }
  mishmesh::AutoAddConfig getAutoAdd() const override { return cfg; }
  void setAutoAdd(const mishmesh::AutoAddConfig& c) override { cfg = c; calls.push_back("setautoadd"); }
  int removeNonChat() override { calls.push_back("removenonchat"); int n=(int)(repeaters.size()+rooms.size()+sensors.size()); repeaters.clear();rooms.clear();sensors.clear(); return n; }
  int removeNonFavourites() override {
    calls.push_back("removenonfav");
    int removed = 0;
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (size_t i = 0; i < l->size(); )
        if (!(*l)[i].favourite) { l->erase(l->begin() + i); removed++; } else i++;
    return removed;
  }
  int removeAll() override { calls.push_back("removeall"); int n=(int)(chats.size()+repeaters.size()+rooms.size()+sensors.size()); chats.clear();repeaters.clear();rooms.clear();sensors.clear(); return n; }
  int countRecentAdverts() const override { return (int)recent.size(); }
  bool getRecentAdvert(int index, mishmesh::ContactView& out) const override {
    if (index < 0 || index >= (int)recent.size()) return false;
    const Row& r = recent[index];
    out.name = r.name.c_str(); out.type = r.type; out.isFavourite = false;
    out.hasPath = r.hasPath; out.hops = r.hasPath ? 1 : 0; out.lastAdvert = r.lastAdvert; out.pubKey = r.pubkey;
    out.hasLocation = r.hasLocation; out.gpsLat = r.gpsLat; out.gpsLon = r.gpsLon; out.heardAt = r.heardAt;
    return true;
  }
  bool isContact(const uint8_t* pk) const override {
    for (auto* l : {&chats, &repeaters, &rooms, &sensors})
      for (const Row& r : *l) if (keyStr(r.pubkey) == keyStr(pk)) return true;
    return false;
  }
  std::string lastSeedArg; int makeIdentityCalls = 0;
  bool makeIdentityHex(const char* seedHex, char* out, int outCap) override {
    makeIdentityCalls++;
    lastSeedArg = seedHex ? seedHex : "";
    if (seedHex && seedHex[0]) {
      if ((int)strlen(seedHex) != 64) return false;
    }
    char fill = (seedHex && seedHex[0]) ? 'b' : 'a';
    if (outCap < 129) return false;
    for (int i = 0; i < 128; i++) out[i] = fill;
    out[128] = 0;
    return true;
  }
};
