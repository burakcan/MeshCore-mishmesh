#include <gtest/gtest.h>
#include <map>
#include <string>
#include <vector>
#include <string.h>
#include <mishmesh/core/AppletStorage.h>
#include <mishmesh/core/Wifi.h>

using namespace mishmesh;

namespace {

struct MemStorage : AppletStorage {
  std::map<std::string, std::vector<uint8_t>> kv;
  uint8_t load(const char* key, uint8_t* dst, uint8_t cap) override {
    auto it = kv.find(key);
    if (it == kv.end()) return 0;
    uint8_t n = (uint8_t)std::min<size_t>(cap, it->second.size());
    memcpy(dst, it->second.data(), n);
    return n;
  }
  bool save(const char* key, const uint8_t* src, uint8_t len) override {
    kv[key] = std::vector<uint8_t>(src, src + len);
    return true;
  }
};

struct Ap {
  std::string ssid;
  int8_t rssi;
  bool secure;
};

struct FakeDriver : WifiDriver {
  bool on = false, scanRunning = false, link = false, scanFails = false;
  int scans = 0, connects = 0, disconnects = 0;
  std::string ssid, password;
  std::vector<Ap> air;
  void power(bool p) override { on = p; }
  void connect(const char* s, const char* p) override {
    ssid = s;
    password = p;
    connects++;
  }
  void disconnect() override {
    link = false;
    disconnects++;
  }
  bool linked() const override { return link; }
  int8_t rssi() const override { return -50; }
  void address(char* out, int cap) const override { snprintf(out, cap, "192.168.1.9"); }
  void startScan() override {
    scanRunning = true;
    scans++;
  }
  int scanDone() override {
    if (scanFails) return scanRunning = false, -2;
    return scanRunning ? (scanRunning = false, (int)air.size()) : (int)air.size();
  }
  bool scanResult(int i, WifiNetwork& out) override {
    if (i >= (int)air.size()) return false;
    snprintf(out.ssid, sizeof(out.ssid), "%s", air[i].ssid.c_str());
    out.rssi = air[i].rssi;
    out.secure = air[i].secure;
    return true;
  }
};

struct Rig {
  MemStorage st;
  FakeDriver drv;
  WifiService wifi;
  uint32_t now = 1000;
  void begin() { wifi.begin(&drv, &st); }
  void step(uint32_t ms = 10) {
    now += ms;
    wifi.loop(now);
  }
};

}  // namespace

TEST(Wifi, StartsOffAndPowersTheRadioWhenEnabled) {
  Rig r;
  r.begin();
  EXPECT_FALSE(r.wifi.enabled());
  EXPECT_EQ(WifiState::Off, r.wifi.state());
  r.wifi.setEnabled(true);
  EXPECT_TRUE(r.drv.on);
  EXPECT_EQ(WifiState::Searching, r.wifi.state());
  r.wifi.setEnabled(false);
  EXPECT_FALSE(r.drv.on);
  EXPECT_EQ(WifiState::Off, r.wifi.state());
}

TEST(Wifi, EnabledSurvivesARestart) {
  Rig r;
  r.begin();
  r.wifi.setEnabled(true);
  Rig r2;
  r2.st = r.st;
  r2.begin();
  EXPECT_TRUE(r2.wifi.enabled());
  EXPECT_TRUE(r2.drv.on);
}

TEST(Wifi, JoinSavesAndConnects) {
  Rig r;
  r.begin();
  r.wifi.join("home", "secret12");
  EXPECT_TRUE(r.wifi.enabled());
  EXPECT_EQ(WifiState::Connecting, r.wifi.state());
  EXPECT_EQ("home", r.drv.ssid);
  EXPECT_EQ("secret12", r.drv.password);
  EXPECT_STREQ("home", r.wifi.ssid());
  r.drv.link = true;
  r.step();
  EXPECT_TRUE(r.wifi.online());
  char ip[20];
  r.wifi.address(ip, sizeof(ip));
  EXPECT_STREQ("192.168.1.9", ip);
}

TEST(Wifi, SavedNetworksSurviveARestartMostRecentFirst) {
  Rig r;
  r.begin();
  r.wifi.join("a", "pa");
  r.wifi.join("b", "");
  r.wifi.join("a", "pa2");
  Rig r2;
  r2.st = r.st;
  r2.begin();
  EXPECT_EQ(2, r2.wifi.savedCount());
  EXPECT_TRUE(r2.wifi.isSaved("a"));
  EXPECT_TRUE(r2.wifi.isSaved("b"));
  // An open network keeps its empty password; the rejoin kept the new one.
  r2.wifi.joinSaved("a");
  EXPECT_EQ("pa2", r2.drv.password);
  r2.wifi.joinSaved("b");
  EXPECT_EQ("", r2.drv.password);
}

TEST(Wifi, TheOldestSavedNetworkFallsOff) {
  Rig r;
  r.begin();
  const char* names[] = {"n1", "n2", "n3", "n4", "n5", "n6"};
  for (const char* n : names) r.wifi.join(n, "pw");
  EXPECT_EQ(WifiService::MAX_SAVED, r.wifi.savedCount());
  EXPECT_FALSE(r.wifi.isSaved("n1"));
  EXPECT_TRUE(r.wifi.isSaved("n6"));
}

TEST(Wifi, EnablingJoinsTheStrongestSavedNetworkInRange) {
  Rig r;
  r.begin();
  r.wifi.join("weak", "p1");
  r.wifi.join("strong", "p2");
  r.wifi.setEnabled(false);
  r.drv.air = {{"weak", -80, true}, {"other", -30, true}, {"strong", -60, true}};
  r.wifi.setEnabled(true);
  r.step();   // starts the scan
  r.step();   // reads it and picks
  EXPECT_EQ(WifiState::Connecting, r.wifi.state());
  EXPECT_EQ("strong", r.drv.ssid);
}

TEST(Wifi, NothingSavedInRangeLooksAgainLater) {
  Rig r;
  r.begin();
  r.wifi.join("home", "p");
  r.wifi.setEnabled(false);
  r.drv.air = {{"cafe", -40, false}};
  r.wifi.setEnabled(true);
  r.step();
  r.step();
  EXPECT_EQ(WifiState::Searching, r.wifi.state());
  int scans = r.drv.scans;
  r.step(WifiService::RESCAN_MS / 2);
  EXPECT_EQ(scans, r.drv.scans);
  r.step(WifiService::RESCAN_MS);
  EXPECT_EQ(scans + 1, r.drv.scans);
}

TEST(Wifi, NoSavedNetworksNeverScansOnItsOwn) {
  Rig r;
  r.begin();
  r.wifi.setEnabled(true);
  r.step(WifiService::RESCAN_MS * 3);
  EXPECT_EQ(0, r.drv.scans);
  r.wifi.scan();
  EXPECT_TRUE(r.wifi.scanning());
}

TEST(Wifi, AJoinThatTimesOutIsMarkedAndAnotherIsTried) {
  Rig r;
  r.begin();
  r.wifi.join("bad", "wrong");
  r.wifi.join("good", "right");
  r.drv.air = {{"bad", -40, true}, {"good", -70, true}};
  r.wifi.joinSaved("bad");
  r.step(WifiService::CONNECT_TIMEOUT_MS);
  EXPECT_EQ(WifiState::Searching, r.wifi.state());
  EXPECT_STREQ("", r.wifi.ssid());
  r.step(WifiService::RESCAN_MS);   // rescan
  r.step();                         // read and pick
  EXPECT_EQ("good", r.drv.ssid);
}

TEST(Wifi, AFailedNetworkShowsInTheList) {
  Rig r;
  r.begin();
  r.wifi.setEnabled(true);
  r.drv.air = {{"bad", -40, true}};
  r.wifi.scan();
  r.step();
  r.wifi.join("bad", "wrong");
  r.step(WifiService::CONNECT_TIMEOUT_MS);
  ASSERT_EQ(1, r.wifi.networkCount());
  EXPECT_TRUE(r.wifi.network(0).failed);
  // Joining again clears it.
  r.wifi.join("bad", "right");
  EXPECT_FALSE(r.wifi.network(0).failed);
}

TEST(Wifi, ALostLinkSearchesAgainRightAway) {
  Rig r;
  r.begin();
  r.wifi.join("home", "p");
  r.drv.link = true;
  r.step();
  ASSERT_TRUE(r.wifi.online());
  r.drv.link = false;
  r.drv.air = {{"home", -60, true}};
  r.step();
  EXPECT_EQ(WifiState::Searching, r.wifi.state());
  r.step();
  r.step();
  EXPECT_EQ(WifiState::Connecting, r.wifi.state());
}

TEST(Wifi, ListPutsTheCurrentNetworkFirstThenSavedThenSignal) {
  Rig r;
  r.begin();
  r.wifi.join("saved", "p");
  r.wifi.join("home", "p");
  r.drv.link = true;
  r.step();   // joined: the radio can scan again
  r.drv.air = {{"loud", -20, true}, {"saved", -75, true}, {"quiet", -90, false},
               {"home", -85, true}, {"loud", -10, true}, {"", -30, true}};
  r.wifi.scan();
  r.step();
  ASSERT_EQ(4, r.wifi.networkCount());   // the duplicate and the hidden one are gone
  EXPECT_STREQ("home", r.wifi.network(0).ssid);
  EXPECT_STREQ("saved", r.wifi.network(1).ssid);
  EXPECT_STREQ("loud", r.wifi.network(2).ssid);
  EXPECT_EQ(-10, r.wifi.network(2).rssi);
  EXPECT_STREQ("quiet", r.wifi.network(3).ssid);
  EXPECT_TRUE(r.wifi.network(1).saved);
  EXPECT_FALSE(r.wifi.network(2).saved);
}

TEST(Wifi, ForgettingTheCurrentNetworkDropsIt) {
  Rig r;
  r.begin();
  r.wifi.join("home", "p");
  r.drv.link = true;
  r.step();
  int d = r.drv.disconnects;
  r.wifi.forget("home");
  EXPECT_FALSE(r.wifi.isSaved("home"));
  EXPECT_EQ(d + 1, r.drv.disconnects);
  EXPECT_EQ(WifiState::Searching, r.wifi.state());
  Rig r2;
  r2.st = r.st;
  r2.begin();
  EXPECT_EQ(0, r2.wifi.savedCount());
}

TEST(Wifi, SeqMovesOnEveryVisibleChange) {
  Rig r;
  r.begin();
  uint32_t s = r.wifi.seq();
  r.wifi.setEnabled(true);
  EXPECT_NE(s, r.wifi.seq());
  s = r.wifi.seq();
  r.step();
  EXPECT_EQ(s, r.wifi.seq());
  r.wifi.scan();
  EXPECT_NE(s, r.wifi.seq());
}

TEST(Wifi, LongNamesAndPasswordsFitTheSlots) {
  Rig r;
  r.begin();
  std::string ssid(32, 's'), pw(WifiService::PASSWORD_MAX, 'p');
  r.wifi.join(ssid.c_str(), pw.c_str());
  Rig r2;
  r2.st = r.st;
  r2.begin();
  r2.wifi.joinSaved(ssid.c_str());
  r2.wifi.setEnabled(true);
  ASSERT_TRUE(r2.wifi.joinSaved(ssid.c_str()));
  EXPECT_EQ(ssid, r2.drv.ssid);
  EXPECT_EQ(pw, r2.drv.password);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(Wifi, AFailedScanKeepsTheLastList) {
  Rig r;
  r.begin();
  r.drv.air = {{"home", -50, true}, {"cafe", -70, false}};
  r.wifi.setEnabled(true);
  r.wifi.scan();
  r.step();
  ASSERT_EQ(2, r.wifi.networkCount());
  r.drv.scanFails = true;
  r.wifi.scan();
  r.step();
  EXPECT_FALSE(r.wifi.scanning());
  EXPECT_EQ(2, r.wifi.networkCount());
}

TEST(Wifi, NoScanStartsWhileJoining) {
  Rig r;
  r.begin();
  r.wifi.join("home", "secret12");
  ASSERT_EQ(WifiState::Connecting, r.wifi.state());
  int before = r.drv.scans;
  r.wifi.scan();
  EXPECT_EQ(before, r.drv.scans);
  EXPECT_FALSE(r.wifi.scanning());
}
