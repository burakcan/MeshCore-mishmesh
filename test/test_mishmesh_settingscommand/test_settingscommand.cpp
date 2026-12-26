#include <gtest/gtest.h>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <mishmesh/core/AppletRegistry.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/SettingsCommand.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/WallpaperUpload.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/sound/SoundEngine.h>
#include "FakeContactsService.h"
#include "FakeMessagesService.h"
#include "FakeToneOutput.h"
#include "MemSdCard.h"

using namespace mishmesh;

namespace {

struct Speaker : FakeToneOutput {
  bool fine = false;
  bool hasFineVolume() const override { return fine; }
};

struct App : AppServices {
  sound::SoundEngine* snd = nullptr;
  WifiService* net = nullptr;
  RadioConfig radio = {910.525f, 62.5f, 7, 5, 22, false};
  float saved = 0;
  uint8_t sleep = 1, home = 2, face = 0, turn = 0, light = 2, wall = 1, date = 0, hash = 0, dm = 0, ch = 0;
  bool h12 = false, autoTime = true, loc = false, gps = false, ble = true, eink = true;
  int cal = 100, city = -1;
  int16_t off = 0;
  const char* nodeName() const override { return "T"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 1700000000; }
  bool bleSupported() const override { return true; }
  bool bleEnabled() const override { return ble; }
  void setBleEnabled(bool on) override { ble = on; }
  WifiService* wifi() override { return net; }
  bool wifiEnabled() const override { return net && net->enabled(); }
  uint8_t wallpaperIndex() const override { return wall; }
  bool shareLocationInAdvert() const override { return loc; }
  void setShareLocationInAdvert(bool on) override { loc = on; }
  uint8_t pathHashMode() const override { return hash; }
  void setPathHashMode(uint8_t m) override { hash = m; }
  void setSoundVolume(uint8_t v) override { snd->setVolume((sound::VolumeLevel)v); }
  uint8_t notifyTone(bool c) const override { return c ? ch : dm; }
  void setNotifyTone(bool c, uint8_t e) override { (c ? ch : dm) = e; }
  bool radioConfig(RadioConfig& o) const override { o = radio; return true; }
  void setRadioConfig(const RadioConfig& c) override { radio = c; }
  float savedRepeatFreq() const override { return saved; }
  void setSavedRepeatFreq(float f) override { saved = f; }
  int repeatFreqCount() const override { return 3; }
  float repeatFreqMhz(int i) const override { static const float F[] = {433.0f, 869.495f, 918.0f}; return F[i]; }
  int16_t tzOffsetMinutes() const override { return resolveTzOffset(city, off, epochSeconds()); }
  void setTzOffsetMinutes(int16_t m) override { off = m; city = -1; }
  int tzCityIndex() const override { return city; }
  void setTzCity(int c) override { city = c; }
  bool timeFormat12h() const override { return h12; }
  void setTimeFormat12h(bool on) override { h12 = on; }
  bool autoTimeSync() const override { return autoTime; }
  void setAutoTimeSync(bool on) override { autoTime = on; }
  uint8_t dateFormat() const override { return date; }
  void setDateFormat(uint8_t f) override { date = f; }
  bool gpsSupported() const override { return true; }
  bool gpsEnabled() const override { return gps; }
  void setGpsEnabled(bool on) override { gps = on; }
  uint8_t screenSleepIndex() const override { return sleep; }
  void setScreenSleepIndex(uint8_t i) override { sleep = i; }
  bool sleepScreenSupported() const override { return eink; }
  uint8_t sleepScreenIndex() const override { return face; }
  void setSleepScreenIndex(uint8_t i) override { face = i; }
  uint8_t sleepOrientation() const override { return turn; }
  void setSleepOrientation(uint8_t i) override { turn = i; }
  uint8_t wakeHomeIndex() const override { return home; }
  void setWakeHomeIndex(uint8_t i) override { home = i; }
  bool screenBrightnessSupported() const override { return !eink; }
  uint8_t screenBrightnessIndex() const override { return light; }
  void setScreenBrightnessIndex(uint8_t i) override { light = i; }
  int batteryCalPercent() const override { return cal; }
  void setBatteryCalibration(int p) override { cal = p; }
};

struct Screen : SettingsScreen {
  App* app = nullptr;
  bool isTouch = false;
  MemCard* card = nullptr;
  WallpaperUpload up;
  int themes = 0, scale = 0, rotation = -1, input = -1, done = 0;
  bool touch() const override { return isTouch; }
  bool scales() const override { return !isTouch; }
  bool turns() const override { return true; }
  void applyScale(int m) override { scale = m; }
  void applyRotation(int r) override { rotation = r; }
  void applyInputRotation(int r) override { input = r; }
  void applyTheme() override { themes++; }
  void applyWallpaper(uint8_t i) override { app->wall = i; }
  const char* touchAppName(int i) const override { return i ? "Contacts" : "Messages"; }
  WallpaperUpload* picture() override { return card ? &up : nullptr; }
  void pictureDone() override { done++; }
  bool hasPicture() override { return hasCustomWallpaper(card, 320, 240); }
};

struct NoRadio : WifiDriver {
  std::string ssid, password;
  void power(bool) override {}
  void connect(const char* s, const char* p) override { ssid = s; password = p; }
  void disconnect() override {}
  bool linked() const override { return false; }
  int8_t rssi() const override { return 0; }
  void address(char* out, int) const override { out[0] = 0; }
  void startScan() override {}
  int scanDone() override { return -1; }
  bool scanResult(int, WifiNetwork&) override { return false; }
};

struct Rig {
  App app;
  Screen screen;
  Speaker speaker;
  sound::SoundEngine snd;
  FakeContactsService contacts;
  FakeMessagesService messages;
  SettingsCommand cmd;
  explicit Rig(bool touch) {
    resetRegistry();
    uiPrefs().resetForTest();
    quickReplyStore().begin(nullptr);
    while (quickReplyStore().count()) quickReplyStore().remove(0);
    speaker.fine = touch;
    snd.begin(&speaker);
    app.snd = &snd;
    app.eink = !touch;
    screen.app = &app;
    screen.isTouch = touch;
    AppletContext ctx;
    ctx.app = &app;
    ctx.contacts = &contacts;
    ctx.messages = &messages;
    ctx.sound = &snd;
    cmd.begin(ctx, &screen);
  }
  std::string say(const std::string& text) {
    char out[166] = "untouched";
    EXPECT_TRUE(cmd.run(text.c_str(), out, sizeof(out)));
    EXPECT_LE(strlen(out), (size_t)SettingsCommand::REPLY_MAX);
    return out;
  }
  std::vector<std::string> pages(const std::string& head) {
    std::vector<std::string> all;
    for (int at = 0, guard = 0; guard < 40; guard++) {
      std::istringstream in(say(head + " " + std::to_string(at)));
      std::string line;
      std::getline(in, line);
      bool last = line[0] == '-';
      int next = atoi(line.c_str());
      while (std::getline(in, line)) all.push_back(line);
      if (last) return all;
      EXPECT_GT(next, at);
      at = next;
    }
    ADD_FAILURE() << "never ended";
    return all;
  }
  struct Entry { char kind; int value, lo, hi; };
  std::map<std::string, Entry> list() {
    std::map<std::string, Entry> m;
    for (auto& l : pages("mm list")) {
      std::istringstream in(l);
      std::string key;
      Entry e = {0, 0, 0, 1};
      in >> key >> e.kind >> e.value;
      if (e.kind == 'n') in >> e.lo >> e.hi;
      EXPECT_EQ(m.count(key), 0u) << key;
      m[key] = e;
    }
    return m;
  }
};

Applet* noApplet() { return nullptr; }

// Every value a board offers can be set, and reads back.
void roundTrip(bool touch) {
  Rig r(touch);
  AppletRegistration a = {noApplet(), "Contacts", 0, Placement::AppMenu, 1, nullptr};
  AppletRegistration hidden = {noApplet(), "Secret", 0, Placement::LaunchOnly, 2, nullptr};
  AppletRegistration b = {noApplet(), "Messages", 0, Placement::AppMenu, 3, nullptr};
  registerApplet(&a);
  registerApplet(&hidden);
  registerApplet(&b);
  MemCard card;
  card.files[customWallpaperPath(false)] = std::vector<uint8_t>(WallpaperUpload::PICTURE_BYTES);
  r.screen.card = &card;
  auto all = r.list();
  EXPECT_GT(all.size(), 30u);
  for (auto& kv : all) {
    int lo = kv.second.lo, hi = kv.second.hi;
    if (kv.second.kind == 'c') {
      auto names = r.pages("mm opts " + kv.first);
      ASSERT_GT(names.size(), 1u) << kv.first;
      for (auto& n : names) EXPECT_FALSE(n.empty()) << kv.first;
      hi = (int)names.size() - 1;
    }
    EXPECT_GE(kv.second.value, lo) << kv.first;
    EXPECT_LE(kv.second.value, hi) << kv.first;
    int step = kv.first == "tzoff" ? 15 : 1;
    for (int v = hi; v >= lo; v -= step) {
      ASSERT_EQ(r.say("mm set " + kv.first + " " + std::to_string(v)), "OK") << kv.first << v;
      ASSERT_EQ(r.list()[kv.first].value, v) << kv.first;
    }
    EXPECT_EQ(r.say("mm set " + kv.first + " " + std::to_string(hi + 1)), "Error: bad value") << kv.first;
    EXPECT_EQ(r.say("mm set " + kv.first + " " + std::to_string(lo - 1)), "Error: bad value") << kv.first;
  }
}

}  // namespace

TEST(SettingsCommand, EverySettingRoundTripsOnButtons) { roundTrip(false); }
TEST(SettingsCommand, EverySettingRoundTripsOnTouch) { roundTrip(true); }

TEST(SettingsCommand, OffersOnlyWhatTheBoardHas) {
  auto mono = Rig(false).list();
  auto touch = Rig(true).list();
  for (const char* k : {"wall", "lock", "light", "volume", "home1"}) {
    EXPECT_EQ(mono.count(k), 0u) << k;
    EXPECT_EQ(touch.count(k), 1u) << k;
  }
  for (const char* k : {"size", "left", "face", "vol", "controls"}) {
    EXPECT_EQ(mono.count(k), 1u) << k;
    EXPECT_EQ(touch.count(k), 0u) << k;
  }
  EXPECT_EQ(mono.count("wifi"), 0u);
  Rig r(false);
  EXPECT_EQ(r.say("mm set wall 2"), "Error: no such setting");
  EXPECT_EQ(r.pages("mm opts wall").size(), 0u);
}

TEST(SettingsCommand, LeavesOtherCommandsAlone) {
  Rig r(false);
  char out[166] = "x";
  EXPECT_FALSE(r.cmd.run("get radio", out, sizeof(out)));
  EXPECT_FALSE(r.cmd.run("mmm", out, sizeof(out)));
  EXPECT_STREQ(out, "x");
  EXPECT_EQ(r.say("mm dance"), "Error: unknown");
  EXPECT_EQ(r.say("mm set"), "Error: no such setting");
  EXPECT_EQ(r.say("mm set dark"), "Error: bad value");
  EXPECT_EQ(r.say("mm set dark 1x"), "Error: bad value");
  r.say("mm list 999");
  r.say("mm opts tz 999");
  EXPECT_FALSE(SettingsCommand().run("mm list 0", out, sizeof(out)));
}

TEST(SettingsCommand, ChangesShowAtOnce) {
  Rig r(false);
  r.say("mm set dark 0");
  EXPECT_EQ(r.screen.themes, 1);
  r.say("mm set dark 0");
  EXPECT_EQ(r.screen.themes, 1);
  r.say("mm set turn 1");
  EXPECT_EQ(r.screen.rotation, 1);
  EXPECT_EQ(r.screen.input, 1);
  r.say("mm set controls 1");
  EXPECT_EQ(r.screen.input, 0);
}

TEST(SettingsCommand, RepeatRemembersTheOldFrequency) {
  Rig r(false);
  r.say("mm set repeat 2");
  EXPECT_TRUE(r.app.radio.repeater);
  EXPECT_FLOAT_EQ(r.app.radio.freqMhz, 869.495f);
  r.say("mm set repeat 0");
  EXPECT_FALSE(r.app.radio.repeater);
  EXPECT_FLOAT_EQ(r.app.radio.freqMhz, 910.525f);
}

TEST(SettingsCommand, FixedOffsetKeepsTheTimeOfTheCity) {
  Rig r(false);
  int city = 1;
  while (worldCityOffsetNow(city - 1, r.app.epochSeconds()) == 0) city++;
  r.say("mm set tz " + std::to_string(city));
  int off = r.list()["tzoff"].value;
  EXPECT_NE(off, 0);
  r.say("mm set tz 0");
  EXPECT_EQ(r.app.city, -1);
  EXPECT_EQ(r.list()["tzoff"].value, off);
}

TEST(SettingsCommand, QuickReplies) {
  Rig r(false);
  EXPECT_EQ(r.say("mm reply set 0 On my way"), "OK");
  EXPECT_EQ(r.say("mm reply set 1 Zo\xc3\xab"), "OK");
  EXPECT_EQ(r.say("mm reply set 0 Later"), "OK");
  EXPECT_EQ(r.say("mm reply get 0"), "2 Later");
  EXPECT_EQ(r.say("mm reply set 5 gap"), "Error: not possible");
  EXPECT_EQ(r.say("mm reply set 0 " + std::string(65, 'x')), "Error: too long");
  EXPECT_EQ(r.say("mm reply get 0"), "2 Later");
  EXPECT_EQ(r.say("mm reply del 0"), "OK");
  EXPECT_EQ(r.say("mm reply get 0"), "1 Zo\xc3\xab");
  EXPECT_EQ(r.say("mm reply del x"), "Error: which one?");
}

TEST(SettingsCommand, JoinsWifi) {
  Rig r(true);
  EXPECT_EQ(r.say("mm wifi state"), "Error: no Wi-Fi here");
  NoRadio radio;
  WifiService net;
  net.begin(&radio, nullptr);
  r.app.net = &net;
  EXPECT_EQ(r.list().count("wifi"), 1u);
  EXPECT_EQ(r.say("mm wifi scan"), "Error: Wi-Fi is off");
  EXPECT_EQ(r.say("mm wifi join My Cafe\tpass word"), "OK");
  EXPECT_EQ(radio.ssid, "My Cafe");
  EXPECT_EQ(radio.password, "pass word");
  EXPECT_EQ(r.say("mm wifi state"), "connecting\nMy Cafe\n");
  EXPECT_EQ(r.say("mm wifi join \tx"), "Error: bad network name");
  EXPECT_EQ(r.say("mm wifi join " + std::string(33, 'n') + "\tx"), "Error: bad network name");
  EXPECT_EQ(r.say("mm wifi forget My Cafe"), "OK");
  EXPECT_FALSE(net.isSaved("My Cafe"));
}

TEST(SettingsCommand, OwnWallpaperNeedsAPicture) {
  Rig r(true);
  const std::string own = "mm set wall " + std::to_string((int)WallpaperChoice::Custom);
  r.app.wall = 1;
  EXPECT_EQ(r.say(own), "Error: no picture on its SD card");   // no slot
  MemCard card;
  r.screen.card = &card;
  EXPECT_EQ(r.say(own), "Error: no picture on its SD card");
  card.files[customWallpaperPath(true)] = std::vector<uint8_t>(WallpaperUpload::PICTURE_BYTES);
  EXPECT_EQ(r.say(own), "Error: no picture on its SD card");   // only the other way up
  EXPECT_EQ(r.app.wall, 1);
  card.files[customWallpaperPath(false)] = std::vector<uint8_t>(WallpaperUpload::PICTURE_BYTES);
  EXPECT_EQ(r.say(own), "OK");
  EXPECT_EQ(r.app.wall, (int)WallpaperChoice::Custom);
  card.inserted = false;
  EXPECT_EQ(r.say(own), "OK");   // already set, and a card that comes back shows it again
  EXPECT_EQ(r.say("mm set wall 2"), "OK");
  EXPECT_EQ(r.say(own), "Error: no picture on its SD card");
}

TEST(SettingsCommand, TakesAPicture) {
  Rig r(true);
  EXPECT_EQ(r.say("mm pic l"), "Error: no card slot here");
  MemCard card;
  r.screen.card = &card;
  r.screen.up.begin(&card);
  card.inserted = false;
  EXPECT_EQ(r.say("mm pic l"), "Error: no SD card");
  card.inserted = true;
  const std::string chunk(160, 'A');   // 120 zero bytes
  for (const char* side : {"l", "p"}) {
    ASSERT_EQ(r.say(std::string("mm pic ") + side), "OK");
    ASSERT_EQ(r.say("mm pic + //8="), "OK");   // ff ff
    for (int left = WallpaperUpload::PICTURE_BYTES - 2; left > 0; left -= 120) {
      int n = left < 120 ? left : 120;
      std::string part = chunk.substr(0, (n * 8 + 5) / 6);
      ASSERT_EQ(r.say("mm pic + " + part), "OK");
    }
    ASSERT_EQ(r.say("mm pic ."), "OK");
  }
  EXPECT_EQ(r.screen.done, 1);
  auto& f = card.files[customWallpaperPath(true)];
  ASSERT_EQ(f.size(), (size_t)WallpaperUpload::PICTURE_BYTES);
  EXPECT_EQ(f[0], 0xff);
  EXPECT_EQ(f[1], 0xff);
  EXPECT_EQ(f[2], 0);

  EXPECT_EQ(r.say("mm pic l"), "OK");
  EXPECT_EQ(r.say("mm pic + AAAA"), "OK");
  EXPECT_EQ(r.say("mm pic ."), "Error: the SD card did not take it");
  EXPECT_EQ(r.say("mm pic l"), "OK");
  EXPECT_EQ(r.say("mm pic + AA*A"), "Error: garbled");
  EXPECT_EQ(card.files.count(customWallpaperTmpPath(false)), 0u);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
