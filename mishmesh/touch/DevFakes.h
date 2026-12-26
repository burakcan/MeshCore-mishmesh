#pragma once

#if defined(MISHMESH_TOUCH_UI) && defined(MISHMESH_FRAME_PROFILE)

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/MessagesService.h>

namespace mishmesh {
namespace touch {

// 64 synthetic chats, so list scrolling can be measured on any node.
struct FakeChats : MessagesService {
  mutable char name[24], preview[40];
  int convoCount() const override { return MAX_CONVOS; }
  bool getConvo(int i, ConvoView& out) const override {
    if (i < 0 || i >= MAX_CONVOS) return false;
    snprintf(name, sizeof(name), i % 3 ? "Contact %d" : "#channel%d", i);
    snprintf(preview, sizeof(preview), "Message preview text for row %d", i);
    out.key = channelKey((uint8_t)i);
    out.isChannel = i % 3 == 0;
    out.name = name;
    out.preview = preview;
    out.lastTime = 1795000000u - i * 600u;
    out.unread = i % 4 == 0 ? (uint16_t)i : 0;
    out.notifyUnread = out.unread;
    return true;
  }
  uint16_t totalUnread() const override { return 0; }
  // Chat 0 holds a full 100-message thread of mixed lengths and senders.
  int messageCount(const ConvoKey& k) const override { return k.type == 1 && k.id[0] == 0 ? PER_CHAT_CAP : 0; }
  bool getMessage(const ConvoKey& k, int i, MessageView& m) const override {
    static const char* const TEXTS[] = {
      "ok",
      "Pong! SPC2 | Path: 7566",
      "Heading out to the ridge repeater now, will check the antenna and report back in an hour or so.",
      "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82, \xD0\xBA\xD0\xB0\xD0\xBA \xD0\xB4\xD0\xB5\xD0\xBB\xD0\xB0?",
      "@[Rob] thanks, got it",
      "G\xC3\xBCnayd\xC4\xB1n! Mesaj\xC4\xB1n\xC4\xB1 ald\xC4\xB1m."};
    static const char* const SENDERS[] = {"Rob", "Alice", "CF01", "Bln_Bot_ZH"};
    if (i < 0 || i >= messageCount(k)) return false;
    m = MessageView();
    m.outbound = i % 3 == 1;
    m.isChannel = true;
    m.kind = m.outbound ? KIND_OUT_CHAN : KIND_INBOUND;
    m.localTime = 1795000000u - (PER_CHAT_CAP - i) * 300u;
    m.senderName = m.outbound ? "" : SENDERS[i % 4];
    m.text = TEXTS[(i * 7) % 6];
    m.heardCount = (uint8_t)(i % 4);
    static const uint8_t PATH[] = {0xAA, 0x12, 0x34};
    m.hops = (uint8_t)(i % 3);
    m.path = PATH;
    m.pathLen = m.hops;   // one-byte hashes
    return true;
  }
  void setActiveConvo(const ConvoKey&) override {}
  void clearActiveConvo() override {}
  int repeatCount(const ConvoKey&, int) const override { return 0; }
  bool getRepeat(const ConvoKey&, int, int, RepeatView&) const override { return false; }
  bool resolveHop(const uint8_t*, uint8_t, const char*&, uint8_t&) const override { return false; }
  void deleteMessage(const ConvoKey&, int) override {}
  void clearConvo(const ConvoKey&) override {}
  void deleteConvo(const ConvoKey&) override {}
  void markUnread(const ConvoKey&) override {}
  void markAllRead() override {}
  bool sendText(const ConvoKey&, const char*) override { return false; }
  uint32_t seq() const override { return 1; }
};
// A repeater that answers without a radio, a moment after it is
// asked. The password is "ok" and renaming it fails.
struct FakeServer : ContactsService {
  static const uint32_t DELAY_MS = 600;
  uint8_t key[PUBKEY_LEN] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6, 0x07};
  bool loggedIn = false, passOk = false;
  bool allowEu = true;
  uint8_t aclPerms = 3;
  char reply[160] = {};
  mutable uint32_t due = 0, seqNo = 1;

  uint32_t seq() const {
    if (due != 0 && (int32_t)(millis() - due) >= 0) {
      due = 0;
      seqNo++;
    }
    return seqNo;
  }
  bool ask() { due = millis() + DELAY_MS; return true; }

  int contactCount() const override { return 1; }
  bool contactAt(int i, ContactView& v) const override {
    if (i != 0) return false;
    v = ContactView();
    v.name = "Hilltop repeater";
    v.type = (uint8_t)ContactKind::Repeater;
    v.pubKey = key;
    return true;
  }
  int countByKind(ContactKind k) const override { return k == ContactKind::Repeater ? 1 : 0; }
  bool getByKind(ContactKind k, int i, ContactView& v) const override {
    return k == ContactKind::Repeater && contactAt(i, v);
  }
  int countFavourites() const override { return 0; }
  bool getFavourite(int, ContactView&) const override { return false; }
  bool setFavourite(const uint8_t*, bool) override { return false; }
  bool renameContact(const uint8_t*, const char*) override { return false; }
  int countDiscovered() const override { return 0; }
  bool getDiscovered(int, ContactView&) const override { return false; }
  bool addDiscovered(const uint8_t*) override { return false; }
  bool selfLocation(int32_t&, int32_t&) const override { return false; }
  bool requestTelemetry(const uint8_t*) override { return ask(); }
  bool resetPath(const uint8_t*) override { return false; }
  bool clearConversation(const uint8_t*) override { return false; }
  bool deleteContact(const uint8_t*) override { return false; }
  uint32_t telemetrySeq() const override { return seq(); }
  bool latestTelemetry(const uint8_t*, TelemetryView& v) const override {
    v = TelemetryView();
    v.valid = true;
    v.count = 2;
    v.fields[0] = {1, 116, 4.05f, 0, 0};   // LPP voltage
    v.fields[1] = {1, 103, 18.5f, 0, 0};   // LPP temperature
    return true;
  }
  bool ping(const uint8_t*) override { return false; }
  uint32_t pingSeq() const override { return 0; }
  bool latestPing(const uint8_t*, PingView&) const override { return false; }
  AutoAddConfig getAutoAdd() const override { return AutoAddConfig(); }
  void setAutoAdd(const AutoAddConfig&) override {}
  int removeNonChat() override { return 0; }
  int removeNonFavourites() override { return 0; }
  int removeAll() override { return 0; }

  bool login(const uint8_t*, const char* password) override {
    passOk = strcmp(password, "ok") == 0;
    return ask();
  }
  uint32_t loginSeq() const override { return seq(); }
  bool loginResult(const uint8_t*, bool& ok, bool& admin, uint8_t& perms) const override {
    ok = admin = passOk;
    perms = 3;
    const_cast<FakeServer*>(this)->loggedIn = passOk;
    return true;
  }
  bool isLoggedIn(const uint8_t*) const override { return loggedIn; }

  bool requestStatus(const uint8_t*) override { return ask(); }
  uint32_t statusSeq() const override { return seq(); }
  bool latestStatus(const uint8_t*, RepeaterStatusView& v) const override {
    v = RepeaterStatusView();
    v.valid = true;
    v.battMilliVolts = 4120;
    v.noiseFloor = -112;
    v.lastRssi = -87;
    v.lastSnrX4 = 29;
    v.packetsRecv = 48210;
    v.packetsSent = 20931;
    v.recvFlood = 44100;
    v.recvDirect = 4110;
    v.sentFlood = 18800;
    v.sentDirect = 2131;
    v.airTxSecs = 8412;
    v.airRxSecs = 40210;
    v.upTimeSecs = 912345;
    v.floodDups = 9120;
    v.directDups = 31;
    v.recvErrors = 12;
    return true;
  }
  uint32_t loginClock(const uint8_t*) const override { return 1795000000u; }

  bool requestAccessList(const uint8_t*) override { return ask(); }
  uint32_t accessListSeq() const override { return seq(); }
  bool latestAccessList(const uint8_t*, AccessListView& v) const override {
    v = AccessListView();
    v.valid = true;
    v.count = 2;
    memcpy(v.entries[0].pubkey, key, 6);
    v.entries[0].perms = aclPerms;
    v.entries[1] = {{0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 1};
    return true;
  }
  bool makeIdentityHex(const char* seed, char* out, int cap) override {
    if (cap < 129 || (seed != nullptr && strlen(seed) != 64)) return false;
    memset(out, 'a', 128);
    out[128] = '\0';
    return true;
  }

  bool sendCliCommand(const uint8_t*, const char* cmd) override {
    static const struct { const char* cmd; const char* reply; } REPLIES[] = {
      {"get name", "> Hilltop repeater"},
      {"get public.key", "> A1B2C3D4E5F6070000000000000000000000000000000000000000000000000A"},
      {"get role", "> repeater"},
      {"get radio", "> 869.618,62.5,8,8"},
      {"get tx", "> 22"},
      {"get repeat", "> on"},
      {"get lat", "> 52.52"},
      {"get lon", "> 13.405"},
      {"region list allowed", "eu,#berlin"},
      {"region list denied", "us"},
      {"neighbors", "A1B2C3D4:75:29\n11223344:4210:-14\n99887766:90210:3"},
      {"ver", "v1.17.0 (Build: 12 Nov 2026)"},
      {"set prv.key", "OK, reboot to apply! New pubkey: BBCCDD"},
      {"set name", "Error, bad chars"},
    };
    snprintf(reply, sizeof(reply), "OK");
    for (const auto& r : REPLIES)
      if (strncmp(cmd, r.cmd, strlen(r.cmd)) == 0) snprintf(reply, sizeof(reply), "%s", r.reply);
    return ask();
  }
  uint32_t cliSeq() const override { return seq(); }
  bool cliResult(const uint8_t*, uint32_t after, bool& ok, const char*& response) const override {
    if (seq() == after) return false;
    ok = true;
    response = reply;
    return true;
  }
};

}  // namespace touch
}  // namespace mishmesh

#endif
