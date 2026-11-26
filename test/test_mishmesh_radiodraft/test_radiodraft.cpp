#include <gtest/gtest.h>
#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/applets/settings/RadioPresets.h>

using namespace mishmesh;

namespace {
struct FakeApp : AppServices {
  float saved = 0.0f;
  int saveCalls = 0;
  float freqs[2] = {869.4f, 869.6f};
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 0; }
  uint32_t epochSeconds() const override { return 0; }
  float savedRepeatFreq() const override { return saved; }
  void setSavedRepeatFreq(float f) override { saved = f; saveCalls++; }
  int repeatFreqCount() const override { return 2; }
  float repeatFreqMhz(int i) const override { return freqs[i]; }
};

RadioDraft loaded(int8_t txMax = 22) {
  RadioDraft d;
  d.load(RadioConfig{915.0f, 250.0f, 10, 5, 17, false}, txMax);
  return d;
}
}  // namespace

TEST(RadioDraft, FrequencyClamps) {
  RadioDraft d = loaded();
  d.setFrequency(100.0f);
  EXPECT_FLOAT_EQ(150.0f, d.cfg.freqMhz);
  EXPECT_TRUE(d.dirty);
  d.setFrequency(3000.0f);
  EXPECT_FLOAT_EQ(2500.0f, d.cfg.freqMhz);
}

TEST(RadioDraft, TxClampsToMax) {
  RadioDraft d = loaded(20);
  d.setTxPower(30);
  EXPECT_EQ(20, d.cfg.txPowerDbm);
  d.setTxPower(-20);
  EXPECT_EQ(-9, d.cfg.txPowerDbm);
}

TEST(RadioDraft, PresetKeepsTx) {
  RadioDraft d = loaded();
  d.applyPreset(0);
  EXPECT_FLOAT_EQ(PRESETS[0].freq, d.cfg.freqMhz);
  EXPECT_FLOAT_EQ(PRESETS[0].bw, d.cfg.bwKhz);
  EXPECT_EQ(PRESETS[0].sf, d.cfg.sf);
  EXPECT_EQ(PRESETS[0].cr, d.cfg.cr);
  EXPECT_EQ(17, d.cfg.txPowerDbm);
  EXPECT_TRUE(d.dirty);
}

TEST(RadioDraft, PresetOutOfRangeIgnored) {
  RadioDraft d = loaded();
  d.applyPreset(-1);
  d.applyPreset(PRESET_COUNT);
  EXPECT_FALSE(d.dirty);
}

TEST(RadioDraft, LoadClearsDirty) {
  RadioDraft d = loaded();
  d.setSf(7);
  EXPECT_TRUE(d.dirty);
  d.load(RadioConfig{915.0f, 250.0f, 10, 5, 17, false}, 22);
  EXPECT_FALSE(d.dirty);
}

TEST(RadioDraft, RepeatOffRestoresSaved) {
  FakeApp app; app.saved = 869.525f;
  RadioDraft d;
  d.load(RadioConfig{869.0f, 250.0f, 10, 5, 17, true}, 22);
  applyRepeatRow(d, 0, app);
  EXPECT_FALSE(d.cfg.repeater);
  EXPECT_FLOAT_EQ(869.525f, d.cfg.freqMhz);
}

TEST(RadioDraft, RepeatOffNoSavedKeepsFreq) {
  FakeApp app;
  RadioDraft d;
  d.load(RadioConfig{869.0f, 250.0f, 10, 5, 17, true}, 22);
  applyRepeatRow(d, 0, app);
  EXPECT_FALSE(d.cfg.repeater);
  EXPECT_FLOAT_EQ(869.0f, d.cfg.freqMhz);
}

TEST(RadioDraft, RepeatFrequencyRowTurnsOn) {
  FakeApp app;
  RadioDraft d = loaded();
  applyRepeatRow(d, 1, app);
  EXPECT_TRUE(d.cfg.repeater);
  EXPECT_FLOAT_EQ(869.4f, d.cfg.freqMhz);
}

TEST(RadioDraft, RepeatRowOfMatches) {
  FakeApp app;
  RadioConfig c{869.6f, 250.0f, 10, 5, 17, true};
  EXPECT_EQ(2, repeatRowOf(c, app));
  c.repeater = false;
  EXPECT_EQ(0, repeatRowOf(c, app));
}

TEST(RadioDraft, RepeatOnFromOffSavesPriorFreq) {
  FakeApp app;
  RadioDraft d = loaded();
  applyRepeatRow(d, 2, app);
  EXPECT_EQ(1, app.saveCalls);
  EXPECT_FLOAT_EQ(915.0f, app.saved);
  EXPECT_TRUE(d.cfg.repeater);
  EXPECT_FLOAT_EQ(869.6f, d.cfg.freqMhz);
}

TEST(RadioDraft, RepeatSwitchingFreqDoesNotResave) {
  FakeApp app;
  RadioDraft d;
  d.load(RadioConfig{869.4f, 250.0f, 10, 5, 17, true}, 22);
  applyRepeatRow(d, 2, app);
  EXPECT_EQ(0, app.saveCalls);
  EXPECT_FLOAT_EQ(869.6f, d.cfg.freqMhz);
}

TEST(RadioDraft, RepeatActiveRowIsNoOp) {
  FakeApp app;
  RadioDraft d;
  d.load(RadioConfig{869.6f, 250.0f, 10, 5, 17, true}, 22);
  applyRepeatRow(d, 2, app);
  EXPECT_FALSE(d.dirty);
  RadioDraft off = loaded();
  applyRepeatRow(off, 0, app);
  EXPECT_FALSE(off.dirty);
  EXPECT_EQ(0, app.saveCalls);
}

TEST(RadioDraft, RepeatOutOfRangeRowIgnored) {
  FakeApp app;
  RadioDraft d = loaded();
  applyRepeatRow(d, 3, app);
  applyRepeatRow(d, -1, app);
  EXPECT_FALSE(d.dirty);
  EXPECT_EQ(0, app.saveCalls);
}

TEST(RadioDraft, RepeatRowOfOnButUnmatchedFreqIsMinusOne) {
  FakeApp app;
  RadioConfig c{900.0f, 250.0f, 10, 5, 17, true};
  EXPECT_EQ(-1, repeatRowOf(c, app));
  c.repeater = false;
  EXPECT_EQ(0, repeatRowOf(c, app));
}

TEST(RadioDraft, RepeatOffFromOffGridFreqStillTurnsOff) {
  FakeApp app;
  RadioDraft d;
  d.load(RadioConfig{900.0f, 250.0f, 10, 5, 17, true}, 22);
  applyRepeatRow(d, 0, app);
  EXPECT_FALSE(d.cfg.repeater);
  EXPECT_TRUE(d.dirty);
}

TEST(RadioDraft, SettersStayCleanOnSameValue) {
  RadioDraft d = loaded();
  d.setFrequency(d.cfg.freqMhz);
  d.setBandwidth(d.cfg.bwKhz);
  d.setSf(d.cfg.sf);
  d.setCr(d.cfg.cr);
  d.setTxPower(d.cfg.txPowerDbm);
  d.setRepeater(d.cfg.repeater);
  EXPECT_FALSE(d.dirty);
  d.setTxPower(1000);
  EXPECT_EQ(d.txMax, d.cfg.txPowerDbm);
}

TEST(RadioDraft, EachSetterMarksDirtyOnChange) {
  RadioDraft d = loaded();
  d.setFrequency(d.cfg.freqMhz + 1.0f); EXPECT_TRUE(d.dirty); d.dirty = false;
  d.setBandwidth(d.cfg.bwKhz == 125.0f ? 250.0f : 125.0f); EXPECT_TRUE(d.dirty); d.dirty = false;
  d.setSf(d.cfg.sf + 1); EXPECT_TRUE(d.dirty); d.dirty = false;
  d.setCr(d.cfg.cr + 1); EXPECT_TRUE(d.dirty); d.dirty = false;
  d.setTxPower(d.cfg.txPowerDbm - 1); EXPECT_TRUE(d.dirty); d.dirty = false;
  d.setRepeater(!d.cfg.repeater); EXPECT_TRUE(d.dirty);
}

TEST(RadioDraft, ApplyPresetSameValuesStaysClean) {
  RadioDraft d = loaded();
  d.applyPreset(0);
  EXPECT_TRUE(d.dirty);
  d.dirty = false;
  d.applyPreset(0);
  EXPECT_FALSE(d.dirty);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
