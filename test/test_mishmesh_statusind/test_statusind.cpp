#include <gtest/gtest.h>
#include <mishmesh/core/StatusIndicators.h>

using namespace mishmesh;

namespace {
struct App : AppServices {
  bool gps = false, fix = false, ble = false, conn = false, rep = false, wifiOn = false, joined = false;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  bool gpsEnabled() const override { return gps; }
  bool gpsHasFix() const override { return fix; }
  bool bleEnabled() const override { return ble; }
  bool bleConnected() const override { return conn; }
  bool repeaterMode() const override { return rep; }
  bool wifiEnabled() const override { return wifiOn; }
  bool wifiOnline() const override { return joined; }
};
}  // namespace

TEST(StatusIndicators, NothingActiveIsEmpty) {
  App app;
  ClockService clock;
  IndicatorState out[8];
  EXPECT_EQ(0, collectIndicators(&app, false, clock, out, 8));
  EXPECT_EQ(0, collectIndicators(nullptr, false, clock, out, 8));
}

TEST(StatusIndicators, OrderMatchesHomeBar) {
  App app;
  app.gps = app.ble = app.rep = true;
  ClockService clock;
  clock.setAlarm(7, 0, true, 1767225600, 0);
  clock.tmToggle(0);
  clock.pmStart(0);
  clock.swToggle(0);
  IndicatorState out[8];
  ASSERT_EQ(8, collectIndicators(&app, true, clock, out, 8));
  const Indicator want[] = {Indicator::Muted, Indicator::Gps, Indicator::Bluetooth, Indicator::Repeater,
                            Indicator::Alarm, Indicator::Timer, Indicator::Pomodoro, Indicator::Stopwatch};
  for (int i = 0; i < 8; i++) EXPECT_EQ(want[i], out[i].what) << i;
}

TEST(StatusIndicators, GpsFixEmphasised) {
  App app;
  app.gps = true;
  ClockService clock;
  IndicatorState out[8];
  ASSERT_EQ(1, collectIndicators(&app, false, clock, out, 8));
  EXPECT_FALSE(out[0].emphasised);
  app.fix = true;
  collectIndicators(&app, false, clock, out, 8);
  EXPECT_TRUE(out[0].emphasised);
}

TEST(StatusIndicators, BleConnectedEmphasised) {
  App app;
  app.ble = true;
  app.conn = true;
  ClockService clock;
  IndicatorState out[8];
  ASSERT_EQ(1, collectIndicators(&app, false, clock, out, 8));
  EXPECT_EQ(Indicator::Bluetooth, out[0].what);
  EXPECT_TRUE(out[0].emphasised);
}

TEST(StatusIndicators, CapTruncates) {
  App app;
  app.gps = app.ble = app.rep = true;
  ClockService clock;
  IndicatorState out[2];
  EXPECT_EQ(2, collectIndicators(&app, true, clock, out, 2));
  EXPECT_EQ(Indicator::Gps, out[1].what);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(StatusIndicators, WifiShownWhenOnEmphasisedWhenJoined) {
  App a;
  ClockService c;
  IndicatorState out[8];
  a.wifiOn = true;
  ASSERT_EQ(1, collectIndicators(&a, false, c, out, 8));
  EXPECT_EQ(Indicator::Wifi, out[0].what);
  EXPECT_FALSE(out[0].emphasised);
  a.joined = true;
  collectIndicators(&a, false, c, out, 8);
  EXPECT_TRUE(out[0].emphasised);
}
