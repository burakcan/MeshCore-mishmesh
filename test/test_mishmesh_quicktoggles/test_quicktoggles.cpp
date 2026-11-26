#include <gtest/gtest.h>
#include <string>
#include <mishmesh/core/QuickToggles.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/sound/SoundEngine.h>

using namespace mishmesh;

namespace {
struct FakeApp : AppServices {
  bool ble = false, bleConn = false, bleSup = true;
  uint32_t pin = 0;
  bool gpsSup = true, gps = false, fix = false;
  int sats = 0;
  int adverts = 0;
  bool lastFlood = false, advertOk = true;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  bool bleSupported() const override { return bleSup; }
  bool bleEnabled() const override { return ble; }
  bool bleConnected() const override { return bleConn; }
  uint32_t blePin() const override { return pin; }
  void setBleEnabled(bool on) override { ble = on; }
  bool gpsSupported() const override { return gpsSup; }
  bool gpsEnabled() const override { return gps; }
  void setGpsEnabled(bool on) override { gps = on; }
  bool gpsHasFix() const override { return fix; }
  int gpsSatellites() const override { return sats; }
  WifiService* wifiSvc = nullptr;
  WifiService* wifi() override { return wifiSvc; }
  bool sendAdvert(bool flood) override {
    adverts++;
    lastFlood = flood;
    return advertOk;
  }
};

std::string state(QuickTile t, FakeApp& app) {
  char buf[32];
  quickTileState(t, &app, nullptr, buf, sizeof(buf));
  return buf;
}

struct LinkedDriver : WifiDriver {
  void power(bool) override {}
  void connect(const char*, const char*) override {}
  void disconnect() override {}
  bool linked() const override { return true; }
  int8_t rssi() const override { return -50; }
  void address(char* out, int cap) const override { snprintf(out, cap, "x"); }
  void startScan() override {}
  int scanDone() override { return 0; }
  bool scanResult(int, WifiNetwork&) override { return false; }
};
}  // namespace

TEST(QuickToggles, BluetoothLeftOutWithoutIt) {
  FakeApp app;
  QuickTile tiles[QUICK_TILE_COUNT];
  EXPECT_EQ(5, quickTiles(&app, tiles));
  EXPECT_EQ(QuickTile::Ble, tiles[0]);
  app.bleSup = false;
  EXPECT_EQ(4, quickTiles(&app, tiles));
  EXPECT_EQ(QuickTile::Sound, tiles[0]);
}

TEST(QuickToggles, States) {
  FakeApp app;
  EXPECT_EQ("off", state(QuickTile::Ble, app));
  app.ble = true;
  EXPECT_EQ("on", state(QuickTile::Ble, app));
  app.pin = 123456;
  EXPECT_EQ("PIN 123456", state(QuickTile::Ble, app));
  app.bleConn = true;
  EXPECT_EQ("connected", state(QuickTile::Ble, app));
  EXPECT_EQ("off", state(QuickTile::Gps, app));
  app.gps = true;
  EXPECT_EQ("searching", state(QuickTile::Gps, app));
  app.fix = true;
  app.sats = 5;
  EXPECT_EQ("5 sats", state(QuickTile::Gps, app));
  app.gpsSup = false;
  EXPECT_EQ("none", state(QuickTile::Gps, app));
  EXPECT_EQ("hold: flood", state(QuickTile::Advert, app));
  EXPECT_STREQ("Bluetooth", quickTileName(QuickTile::Ble));
}

TEST(QuickToggles, ActionsReportWhatHappened) {
  FakeApp app;
  EXPECT_STREQ("Bluetooth on", quickTileActivate(QuickTile::Ble, false, &app, nullptr));
  EXPECT_TRUE(app.ble);
  EXPECT_STREQ("Zero-hop advert sent", quickTileActivate(QuickTile::Advert, false, &app, nullptr));
  EXPECT_STREQ("Flood advert sent", quickTileActivate(QuickTile::Advert, true, &app, nullptr));
  EXPECT_TRUE(app.lastFlood);
  app.advertOk = false;
  EXPECT_STREQ("Advert failed", quickTileActivate(QuickTile::Advert, false, &app, nullptr));
  EXPECT_EQ(nullptr, quickTileActivate(QuickTile::Gps, false, &app, nullptr));
  EXPECT_TRUE(app.gps);
  app.gpsSup = false;
  EXPECT_STREQ("No GPS", quickTileActivate(QuickTile::Gps, false, &app, nullptr));
  bool dark = uiPrefs().darkMode();
  EXPECT_EQ(nullptr, quickTileActivate(QuickTile::Theme, false, &app, nullptr));
  EXPECT_NE(dark, uiPrefs().darkMode());
  EXPECT_EQ(dark, quickTileOn(QuickTile::Theme, &app, nullptr));   // filled = light
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(QuickToggles, WifiOnlyWhereTheAppHasIt) {
  FakeApp app;
  QuickTile tiles[QUICK_TILE_COUNT];
  int n = quickTiles(&app, tiles);
  for (int i = 0; i < n; i++) EXPECT_NE(QuickTile::Wifi, tiles[i]);
  WifiService w;
  app.wifiSvc = &w;
  EXPECT_EQ(n + 1, quickTiles(&app, tiles));
  EXPECT_EQ(QuickTile::Wifi, tiles[1]);
}

TEST(QuickToggles, WifiStatesAndToggle) {
  FakeApp app;
  WifiService w;
  app.wifiSvc = &w;
  EXPECT_EQ("off", state(QuickTile::Wifi, app));
  EXPECT_FALSE(quickTileOn(QuickTile::Wifi, &app, nullptr));
  EXPECT_STREQ("Wi-Fi on", quickTileActivate(QuickTile::Wifi, false, &app, nullptr));
  EXPECT_TRUE(quickTileOn(QuickTile::Wifi, &app, nullptr));
  EXPECT_EQ("not connected", state(QuickTile::Wifi, app));
  EXPECT_STREQ("Wi-Fi off", quickTileActivate(QuickTile::Wifi, false, &app, nullptr));
}

TEST(QuickToggles, SentenceCaseLeavesANetworkNameAlone) {
  FakeApp app;
  LinkedDriver d;
  WifiService w;
  w.begin(&d, nullptr);
  w.join("myhome", "pw");
  w.loop(10);
  ASSERT_TRUE(w.online());
  app.wifiSvc = &w;
  char buf[40];
  quickTileState(QuickTile::Wifi, &app, nullptr, buf, sizeof(buf), true);
  EXPECT_STREQ("myhome", buf);
  quickTileState(QuickTile::Ble, &app, nullptr, buf, sizeof(buf), true);
  EXPECT_STREQ("Off", buf);
}

TEST(QuickToggles, RotateOnlyWhereTheAppCanTurn) {
  FakeApp app;
  QuickTile tiles[QUICK_TILE_COUNT];
  int n = quickTiles(&app, tiles);
  for (int i = 0; i < n; i++) EXPECT_NE(QuickTile::Rotate, tiles[i]);
  n = quickTiles(nullptr, tiles);
  for (int i = 0; i < n; i++) EXPECT_NE(QuickTile::Rotate, tiles[i]);
}

namespace {
struct TurningApp : FakeApp {
  int quarters = 0;
  int toggles = 0;
  bool rotationSupported() const override { return true; }
  void toggleOrientation() override {
    toggles++;
    quarters ^= 1;
    uiPrefs().setRotation(quarters);
  }
};
}  // namespace

TEST(QuickToggles, RotateTogglesOrientation) {
  TurningApp app;
  uiPrefs().setRotation(0);
  QuickTile tiles[QUICK_TILE_COUNT];
  int n = quickTiles(&app, tiles);
  ASSERT_LE(n, QUICK_TILE_COUNT);
  bool found = false;
  for (int i = 0; i < n; i++) found = found || tiles[i] == QuickTile::Rotate;
  EXPECT_TRUE(found);
  EXPECT_STREQ("Rotate", quickTileName(QuickTile::Rotate));
  EXPECT_FALSE(quickTileOn(QuickTile::Rotate, &app, nullptr));
  EXPECT_EQ("landscape", state(QuickTile::Rotate, app));
  char buf[32];
  quickTileState(QuickTile::Rotate, &app, nullptr, buf, sizeof(buf), true);
  EXPECT_STREQ("Landscape", buf);

  bool dark = uiPrefs().darkMode();
  EXPECT_EQ(nullptr, quickTileActivate(QuickTile::Rotate, false, &app, nullptr));
  EXPECT_EQ(1, app.toggles);
  EXPECT_EQ(dark, uiPrefs().darkMode());
  EXPECT_TRUE(quickTileOn(QuickTile::Rotate, &app, nullptr));
  quickTileState(QuickTile::Rotate, &app, nullptr, buf, sizeof(buf), true);
  EXPECT_STREQ("Portrait", buf);

  uiPrefs().setRotation(3);
  EXPECT_TRUE(quickTileOn(QuickTile::Rotate, &app, nullptr));
  uiPrefs().setRotation(2);
  EXPECT_FALSE(quickTileOn(QuickTile::Rotate, &app, nullptr));
  uiPrefs().setRotation(0);
}
