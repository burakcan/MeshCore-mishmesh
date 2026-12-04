#include <gtest/gtest.h>
#include <string>
#include <string.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/applets/settings/SetupDraft.h>

using namespace mishmesh;

namespace {
struct FakeApp : AppServices {
  std::string name = "node";
  RadioConfig radio = {PRESETS[1].freq, PRESETS[1].bw, PRESETS[1].sf, PRESETS[1].cr, 17, false};
  int city = 3;
  bool autoSync = true, gps = false, done = false;
  int writes = 0;
  const char* nodeName() const override { return name.c_str(); }
  bool setNodeName(const char* n) override { name = n; writes++; return true; }
  uint16_t batteryMillivolts() const override { return 0; }
  uint32_t epochSeconds() const override { return 0; }
  bool radioConfig(RadioConfig& out) const override { out = radio; return true; }
  void setRadioConfig(const RadioConfig& c) override { radio = c; writes++; }
  bool gpsSupported() const override { return true; }
  bool gpsEnabled() const override { return gps; }
  void setGpsEnabled(bool on) override { gps = on; writes++; }
  int tzCityIndex() const override { return city; }
  void setTzCity(int c) override { city = c; writes++; }
  bool autoTimeSync() const override { return autoSync; }
  void setAutoTimeSync(bool on) override { autoSync = on; writes++; }
  void markOnboardingComplete() override { done = true; }
};
}  // namespace

TEST(SetupDraft, UntouchedDraftWritesNothing) {
  FakeApp app;
  SetupDraft d;
  d.load(app);
  EXPECT_EQ(1, d.preset);
  d.apply(app);
  EXPECT_EQ(0, app.writes);
  EXPECT_TRUE(app.done);
}

TEST(SetupDraft, WritesOnlyChangesAndKeepsTxPower) {
  FakeApp app;
  SetupDraft d;
  d.load(app);
  strcpy(d.name, "hill");
  d.preset = 0;
  d.apply(app);
  EXPECT_EQ(2, app.writes);
  EXPECT_EQ("hill", app.name);
  EXPECT_FLOAT_EQ(PRESETS[0].freq, app.radio.freqMhz);
  EXPECT_EQ(17, app.radio.txPowerDbm);
}

TEST(SetupDraft, InvalidNameIsNotApplied) {
  FakeApp app;
  SetupDraft d;
  d.load(app);
  strcpy(d.name, "a:b");
  d.apply(app);
  EXPECT_EQ("node", app.name);
}

int main(int argc, char** argv) { ::testing::InitGoogleTest(&argc, argv); return RUN_ALL_TESTS(); }
