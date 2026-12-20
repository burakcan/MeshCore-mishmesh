#pragma once

#include <Arduino.h>
#include <emscripten.h>
#include <map>
#include <string>
#include <time.h>
#include <vector>
#include <mishmesh/core/AirtimeHistory.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/core/ScreenSleep.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/sound/SoundEngine.h>
#include "FakeContactsService.h"
#include "FakeMessagesService.h"

// build.sh passes the versions unquoted.
#define SIM_STR_(x) #x
#define SIM_STR(x) SIM_STR_(x)

// The page is the radio: these hand it what the UI wants to transmit or play.
// `to` is the first key byte of a contact, or the channel index.
EM_JS(void, pageSend, (int channel, int to, const char* text, int ack), {
  if (Module.onSend) Module.onSend({ channel: !!channel, to, text: UTF8ToString(text), ack });
});
EM_JS(void, pageTone, (int hz, int volume), { if (Module.onTone) Module.onTone(hz, volume); });
EM_JS(void, pageAdvert, (int flood), { if (Module.onAdvert) Module.onAdvert(!!flood); });

namespace sim {

using namespace mishmesh;

struct Person { const char* name; uint8_t id; ContactKind kind; bool fav; int32_t lat, lon; };

// Both radios know the same village. The first two rows are the radios.
static const Person VILLAGE[] = {
  {"Biscuit",    0xB1, ContactKind::Chat,     true,  46502000, 11353000},
  {"Pickle",     0xF1, ContactKind::Chat,     true,  46511000, 11391000},
  {"Nonna",      0x90, ContactKind::Chat,     true,  46495000, 11342000},
  {"Gus",        0x65, ContactKind::Chat,     false, 46520000, 11370000},
  {"Cpt. Toast", 0x7C, ContactKind::Chat,     false, 46481000, 11399000},
  {"Goat Hill",  0xA4, ContactKind::Repeater, true,  46533000, 11362000},
  {"Old Tower",  0x07, ContactKind::Repeater, false, 46507000, 11410000},
  {"Bakery BBS", 0xBA, ContactKind::Room,     false, 46499000, 11350000},
  {"Greenhouse", 0x6E, ContactKind::Sensor,   false, 46494000, 11339000},
};
static const int VILLAGE_SIZE = sizeof(VILLAGE) / sizeof(VILLAGE[0]);

static void keyOf(uint8_t id, uint8_t* pk) {
  for (int i = 0; i < PUBKEY_LEN; i++) pk[i] = (uint8_t)(id + i * 37 * (i > 0));
}
static ConvoKey dmKey(uint8_t id) {
  uint8_t pk[PUBKEY_LEN];
  keyOf(id, pk);
  return directKey(pk);
}
static uint32_t epoch() { return (uint32_t)time(nullptr); }

struct Storage : AppletStorage {
  std::map<std::string, std::string> kv;
  uint8_t load(const char* key, uint8_t* dst, uint8_t cap) override {
    auto it = kv.find(key);
    if (it == kv.end()) return 0;
    size_t n = it->second.size() < cap ? it->second.size() : cap;
    memcpy(dst, it->second.data(), n);
    return (uint8_t)n;
  }
  bool save(const char* key, const uint8_t* src, uint8_t len) override {
    kv[key] = std::string((const char*)src, len);
    return true;
  }
};

struct Tone : sound::IToneOutput {
  void begin() override {}
  void tone(uint16_t hz, sound::VolumeLevel v) override { pageTone(hz, (int)v); }
  void silence() override { pageTone(0, 0); }
#ifdef MISHMESH_TOUCH_UI
  bool hasFineVolume() const override { return true; }
#endif
};

// The village has three networks, and any password will do.
struct Air : WifiDriver {
  std::string name;
  bool on = false;
  uint32_t linkAt = 0, scanAt = 0;
  void power(bool p) override { on = p; name.clear(); }
  void connect(const char* s, const char*) override { name = s; linkAt = millis() + 1400; }
  void disconnect() override { name.clear(); }
  bool linked() const override { return on && !name.empty() && (int32_t)(millis() - linkAt) >= 0; }
  int8_t rssi() const override { return -58; }
  void address(char* out, int cap) const override { snprintf(out, cap, "192.168.1.42"); }
  void startScan() override { scanAt = millis() + 900; }
  int scanDone() override { return (int32_t)(millis() - scanAt) < 0 ? -1 : 3; }
  bool scanResult(int i, WifiNetwork& o) override {
    static const struct { const char* n; int8_t rssi; bool secure; } NETS[] = {
      {"Nonna_5G", -51, true}, {"Bakery Guest", -67, false}, {"Harbour Office", -80, true}};
    if (i < 0 || i > 2) return false;
    o = {};
    snprintf(o.ssid, sizeof(o.ssid), "%s", NETS[i].n);
    o.rssi = NETS[i].rssi;
    o.secure = NETS[i].secure;
    return true;
  }
};

struct App : AppServices {
  std::string name;
  RadioConfig radio = {869.618f, 62.5f, 8, 8, 22, false};
  AirtimeHistory air;
  uint32_t txMs = 634000, rxMs = 5120000;
  int16_t tz = 0;
  int city = -1;
  bool ble = true, h12 = false, autoTime = true, gps = false, shareLoc = false;
  uint8_t dateFmt = 0, wall = 1, hashMode = 0, sleepIdx = 1, homeIdx = 2, bright = 2;
  uint8_t toneCh = 0, toneDm = 0, sleepFace = 0;
  bool eink = false;
  int cal = 100;
  float savedFreq = 0;
  sound::SoundEngine* snd = nullptr;
  WifiService* net = nullptr;
  SdCard* card = nullptr;

  WifiService* wifi() override { return net; }
  bool wifiEnabled() const override { return net && net->enabled(); }
  bool wifiOnline() const override { return net && net->online(); }
  SdCard* sdCard() override { return card; }
  float savedRepeatFreq() const override { return savedFreq; }
  void setSavedRepeatFreq(float f) override { savedFreq = f; }
  int repeatFreqCount() const override { return 3; }
  float repeatFreqMhz(int i) const override { static const float F[] = {433.0f, 869.495f, 918.0f}; return F[i]; }
  bool repeaterMode() const override { return radio.repeater; }
  const char* nodeName() const override { return name.c_str(); }
  bool setNodeName(const char* n) override { name = n; return true; }
  uint16_t batteryMillivolts() const override { return 4020; }
  uint16_t batteryMillivoltsLive() const override { return 4020; }
  int batteryCalPercent() const override { return cal; }
  void setBatteryCalibration(int p) override { cal = p; }
  uint32_t epochSeconds() const override { return epoch(); }
  bool systemStats(SystemStats& o) const override {
    o.heapFreeBytes = 48200; o.heapTotalBytes = 256000;
    o.contactsUsed = VILLAGE_SIZE - 1; o.contactsMax = 350;
    o.storageUsedKb = 212; o.storageTotalKb = 2048;
    o.uptimeSecs = 20880 + millis() / 1000;
    o.batteryMv = 4020; o.mcuTempC10 = 241;
    o.meshcoreVersion = SIM_STR(SIM_MC_VERSION); o.mishmeshVersion = SIM_STR(SIM_MM_VERSION);
    return true;
  }
  bool bleSupported() const override { return true; }
  bool bleEnabled() const override { return ble; }
  uint32_t blePin() const override { return 123456; }
  void setBleEnabled(bool on) override { ble = on; }
  uint8_t wallpaperIndex() const override { return wall; }
  void setWallpaperIndex(uint8_t i) override { wall = i; }
  bool sendAdvert(bool flood) override { txMs += 400; pageAdvert(flood); return true; }
  bool shareLocationInAdvert() const override { return shareLoc; }
  void setShareLocationInAdvert(bool on) override { shareLoc = on; }
  uint8_t pathHashMode() const override { return hashMode; }
  void setPathHashMode(uint8_t m) override { hashMode = m; }
  void setSoundVolume(uint8_t l) override { if (snd) snd->setVolume((sound::VolumeLevel)l); }
  uint8_t notifyTone(bool ch) const override { return ch ? toneCh : toneDm; }
  void setNotifyTone(bool ch, uint8_t e) override { (ch ? toneCh : toneDm) = e; }
  bool radioConfig(RadioConfig& o) const override { o = radio; return true; }
  void setRadioConfig(const RadioConfig& c) override { radio = c; }
  int16_t tzOffsetMinutes() const override { return resolveTzOffset(city, tz, epoch()); }
  void setTzOffsetMinutes(int16_t m) override { tz = m; city = -1; }
  int tzCityIndex() const override { return city; }
  void setTzCity(int c) override { city = c; }
  bool timeFormat12h() const override { return h12; }
  void setTimeFormat12h(bool on) override { h12 = on; }
  bool autoTimeSync() const override { return autoTime; }
  void setAutoTimeSync(bool on) override { autoTime = on; }
  uint8_t dateFormat() const override { return dateFmt; }
  void setDateFormat(uint8_t f) override { dateFmt = f; }
  bool gpsSupported() const override { return true; }
  bool gpsEnabled() const override { return gps; }
  void setGpsEnabled(bool on) override { gps = on; }
  bool gpsHasFix() const override { return gps; }
  int gpsSatellites() const override { return gps ? 9 : 0; }
  uint8_t screenSleepIndex() const override { return sleepIdx; }
  void setScreenSleepIndex(uint8_t i) override { sleepIdx = i; }
  uint8_t wakeHomeIndex() const override { return homeIdx; }
  void setWakeHomeIndex(uint8_t i) override { homeIdx = i; }
  bool sleepScreenSupported() const override { return eink; }
  uint8_t sleepScreenIndex() const override { return sleepFace; }
  void setSleepScreenIndex(uint8_t i) override { sleepFace = i; }
  bool screenBrightnessSupported() const override { return !eink; }
  uint8_t screenBrightnessIndex() const override { return bright; }
  void setScreenBrightnessIndex(uint8_t i) override { bright = i; }
  void selfPublicKeyHex(char* out, size_t cap, int bytes) const override {
    out[0] = 0;
    uint8_t pk[PUBKEY_LEN];
    keyOf(name == "Pickle" ? 0xF1 : 0xB1, pk);
    for (int i = 0; i < bytes && (size_t)(2 * i + 2) < cap; i++) snprintf(out + 2 * i, 3, "%02X", pk[i]);
  }
  bool airtimeStats(AirtimeStats& o) const override {
    o.txTotalMs = txMs; o.rxTotalMs = rxMs;
    o.windowMs = 3600000; o.txBudgetMax = 360000; o.txBudgetMs = 246000;
    o.sentFlood = 512; o.sentDirect = 465; o.recvFlood = 1103; o.recvDirect = 739;
    o.history = &air;
    return true;
  }
  void seedAirtime() {
    uint32_t tx = 0, rx = 0;
    air.tick(1, 0, 0);
    for (int m = 1; m < AirtimeHistory::BUCKETS; m++) {
      tx += 300 + (m * 7919) % 4200;
      rx += 900 + (m * 104729) % 9000;
      air.tick((uint32_t)m * 60000, tx, rx);
    }
  }
};

// Answers arrive a beat after they are asked for, as they do over the air.
struct Contacts : FakeContactsService {
  enum Ask { None, Telemetry, Ping, Login, Status, Cli, Acl, Discover };
  struct Due { Ask what; uint32_t at; uint8_t key[6]; };
  std::vector<Due> due;
  std::string cliNext;
  std::map<std::string, std::string> settings;

  void seed(uint8_t self) {
    for (const Person& p : VILLAGE) {
      if (p.id == self) { hasSelfLoc = true; selfLat = p.lat; selfLon = p.lon; continue; }
      Row r;
      r.name = p.name;
      keyOf(p.id, r.pubkey);
      r.favourite = p.fav; r.type = (uint8_t)p.kind;
      r.lastAdvert = r.heardAt = epoch() - 60 * (p.id % 50 + 2);
      r.hasLocation = true; r.gpsLat = p.lat; r.gpsLon = p.lon;
      const_cast<std::vector<Row>&>(list(p.kind)).push_back(r);
      recent.push_back(r);
    }
    settings = {{"name", "Goat Hill"}, {"role", "repeater"}, {"radio", "869.618,62.5,8,8"},
                {"tx", "22"}, {"repeat", "on"}, {"lat", "46.533"}, {"lon", "11.362"},
                {"owner.info", "Ask the goats"}, {"advert.interval", "120"},
                {"flood.advert.interval", "12"},
                {"public.key", "A425000000000000000000000000000000000000000000000000000000000000"}};
  }
  bool ask(Ask what, const uint8_t* pk, uint32_t ms = 900) {
    Due d = {what, millis() + ms, {}};
    if (pk) memcpy(d.key, pk, 6);
    due.push_back(d);
    return true;
  }
  void answer(const Due& d) {
    switch (d.what) {
      case Telemetry:
        telem = TelemetryView();
        telem.valid = true;
        telem.count = 3;
        telem.fields[0] = {1, 116, 4.05f, 0, 0};
        telem.fields[1] = {1, 103, 18.5f, 0, 0};
        telem.fields[2] = {1, 104, 61.0f, 0, 0};
        telemSeq++;
        break;
      case Ping:
        pingResult.replied = true; pingResult.rttMs = 412; pingResult.hops = 1;
        pingResult.snrUs = 9.5f; pingResult.snrThem = 7.25f;
        pingSeqVal++;
        break;
      case Login: loginOk = loginAdmin = loggedIn = true; loginPerms = 3; loginClockVal = epoch(); loginSeqVal++; break;
      case Status: {
        RepeaterStatusView v = {};
        v.battMilliVolts = 4120; v.noiseFloor = -112; v.lastRssi = -87; v.lastSnrX4 = 29;
        v.packetsRecv = 48210 + millis() / 700; v.packetsSent = 20931 + millis() / 1500;
        v.recvFlood = 44100; v.recvDirect = 4110; v.sentFlood = 18800; v.sentDirect = 2131;
        v.airTxSecs = 8412; v.airRxSecs = 40210; v.upTimeSecs = 912345 + millis() / 1000;
        v.floodDups = 9120; v.directDups = 31; v.recvErrors = 12;
        simulateStatus(d.key, v);
        break;
      }
      case Cli: simulateCliReply(d.key, cliNext.c_str()); break;
      case Acl: {
        AccessListView v = {};
        v.count = 2;
        v.entries[0].pubkey[0] = 0xB1; v.entries[0].perms = 3;
        v.entries[1].pubkey[0] = 0x90; v.entries[1].perms = 1;
        simulateAccessList(d.key, v);
        break;
      }
      case Discover:
        for (const Row& r : repeaters) simulateDiscoverResult(r.pubkey, r.type, 31);
        for (const Row& r : sensors) simulateDiscoverResult(r.pubkey, r.type, 12);
        discoverScan = false;
        discoverSeqVal++;
        break;
      default: break;
    }
  }
  void tick() {
    for (size_t i = 0; i < due.size();) {
      if ((int32_t)(millis() - due[i].at) < 0) { i++; continue; }
      Due d = due[i];
      due.erase(due.begin() + i);
      answer(d);
    }
  }
  bool requestTelemetry(const uint8_t* pk) override { return ask(Telemetry, pk); }
  bool ping(const uint8_t* pk) override { return ask(Ping, pk, 600); }
  bool login(const uint8_t* pk, const char*) override { return ask(Login, pk, 1100); }
  bool requestStatus(const uint8_t* pk) override { return ask(Status, pk); }
  bool requestAccessList(const uint8_t* pk) override { return ask(Acl, pk); }
  bool startNodeDiscover(uint8_t mask) override {
    discoverResults.clear();
    discoverScan = true;
    lastDiscoverMask = mask;
    return ask(Discover, nullptr, 1500);
  }
  bool sendCliCommand(const uint8_t* pk, const char* cmd) override {
    std::string c = cmd ? cmd : "";
    cliNext = "OK";
    if (c.rfind("get ", 0) == 0) {
      auto it = settings.find(c.substr(4));
      cliNext = it == settings.end() ? "??: " + c.substr(4) : "> " + it->second;
    } else if (c.rfind("set ", 0) == 0) {
      size_t sp = c.find(' ', 4);
      if (sp != std::string::npos) settings[c.substr(4, sp - 4)] = c.substr(sp + 1);
    } else if (c == "region list allowed") cliNext = "eu,#village";
    else if (c == "region list denied") cliNext = "us";
    else if (c == "neighbors") cliNext = "07250000:75:29\nB1250000:42:38\nF1250000:310:-6";
    else if (c == "ver") cliNext = SIM_STR(SIM_MC_VERSION);
    else if (c == "clock") cliNext = "Time to buy a goat";
    return ask(Cli, pk, 700);
  }
};

struct Messages : FakeMessagesService {
  Contacts* contacts = nullptr;
  std::vector<std::string> channels = {"Public", "#gossip"};
  uint32_t nextAck = 1;
  mutable std::string nb, who, body;

  static int channelOf(const ConvoKey& k) { return k.id[0]; }
  const char* nameOf(const ConvoKey& k) const {
    if (k.type == 1) return channelOf(k) < (int)channels.size() ? channels[channelOf(k)].c_str() : "?";
    ContactView v;
    for (int i = 0; i < contacts->contactCount(); i++)
      if (contacts->contactAt(i, v) && memcmp(v.pubKey, k.id, 6) == 0) return v.name;
    return "?";
  }
  bool getConvo(int i, ConvoView& o) const override {
    if (!FakeMessagesService::getConvo(i, o)) return false;
    nb = nameOf(o.key);
    o.name = nb.c_str();
    return true;
  }
  uint16_t totalNotifyUnread() const override { return store.totalNotifyUnread(); }
  bool getMessage(const ConvoKey& k, int i, MessageView& o) const override {
    if (!FakeMessagesService::getMessage(k, i, o)) return false;
    who.clear();
    if (k.type == 1 && !o.outbound) {
      body = o.text;
      size_t sep = body.find(": ");
      if (sep != std::string::npos) {
        who = body.substr(0, sep);
        body = body.substr(sep + 2);
        o.text = body.c_str();
      }
    }
    o.senderName = who.c_str();
    return true;
  }
  bool resolveHop(const uint8_t* hash, uint8_t, const char*& name, uint8_t& known) const override {
    for (const Person& p : VILLAGE)
      if (p.id == hash[0]) { name = p.name; known = 1; return true; }
    name = ""; known = 0;
    return false;
  }
  bool sendText(const ConvoKey& k, const char* text) override {
    uint32_t ack = nextAck++, now = epoch();
    uint16_t len = (uint16_t)strlen(text);
    if (k.type == 1) store.appendOutboundChannel(k, text, len, now, now);
    else store.appendOutboundDM(k, text, len, now, now, ack, millis());
    pageSend(k.type == 1, k.id[0], text, (int)ack);
    return true;
  }
  ChanResult addChannel(const std::string& n) {
    for (auto& c : channels) if (c == n) return ChanResult::Duplicate;
    if (channels.size() >= 8) return ChanResult::Full;
    channels.push_back(n);
    store.ensureChannel((uint8_t)(channels.size() - 1));
    return ChanResult::Ok;
  }
  ChanResult createPrivateChannel(const char* n) override { return addChannel(n); }
  ChanResult joinPrivateChannel(const char* n, const char*) override { return addChannel(n); }
  ChanResult joinPublicChannel() override { return ChanResult::Duplicate; }
  ChanResult joinHashtagChannel(const char* n) override { return addChannel(n[0] == '#' ? n : std::string("#") + n); }
  bool publicChannelJoined() const override { return true; }
};

}  // namespace sim
