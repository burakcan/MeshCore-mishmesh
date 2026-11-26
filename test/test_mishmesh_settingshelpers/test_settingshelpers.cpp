#include <gtest/gtest.h>
#include <string.h>
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/applets/settings/BatterySettingsPanel.h>
#include <mishmesh/applets/settings/TimeSettingsPanel.h>
#include <mishmesh/applets/settings/ExperimentalSettingsPanel.h>

using namespace mishmesh;

static LocalTime mk(int16_t y, uint8_t mo, uint8_t d, uint8_t h = 0, uint8_t mi = 0) {
  LocalTime lt = {};
  lt.year = y; lt.month = mo; lt.day = d; lt.hour = h; lt.minute = mi;
  return lt;
}

TEST(SettingsHelpers, StepDayWraps) {
  LocalTime lt = mk(2025, 1, 31);
  stepLocalTime(lt, TimeField::Day, +1);
  EXPECT_EQ(1, lt.day);
}

TEST(SettingsHelpers, StepMonthClampsDay) {
  LocalTime a = mk(2025, 1, 31);
  stepLocalTime(a, TimeField::Month, +1);
  EXPECT_EQ(2, a.month);
  EXPECT_EQ(28, a.day);
  LocalTime b = mk(2024, 1, 31);
  stepLocalTime(b, TimeField::Month, +1);
  EXPECT_EQ(29, b.day);
}

TEST(SettingsHelpers, StepYearClamps) {
  LocalTime lt = mk(2099, 6, 1);
  stepLocalTime(lt, TimeField::Year, +1);
  EXPECT_EQ(2099, lt.year);
}

TEST(SettingsHelpers, StepHourWrapsNegative) {
  LocalTime lt = mk(2025, 6, 1, 0);
  stepLocalTime(lt, TimeField::Hour, -1);
  EXPECT_EQ(23, lt.hour);
}

TEST(SettingsHelpers, BattModeLabels) {
  EXPECT_STREQ("Gauge", battModeLabel(0));
  EXPECT_STREQ("Percent", battModeLabel(1));
  EXPECT_STREQ("Voltage", battModeLabel(2));
}

TEST(SettingsHelpers, BattCalLabelFormat) {
  char buf[24];
  battCalLabel(buf, sizeof(buf), 103, 4012);
  EXPECT_STREQ("103%  4.01V", buf);
}

TEST(SettingsHelpers, RingVolumeSystem) {
  EXPECT_STREQ("System", ringVolumeName(0));
  EXPECT_STREQ("Low", ringVolumeName(1));
}

TEST(SettingsHelpers, PathHashLabelFallback) {
  EXPECT_STREQ("1 byte", pathHashLabel(0));
  EXPECT_STREQ("2 byte", pathHashLabel(1));
  EXPECT_STREQ("3 byte", pathHashLabel(2));
  EXPECT_STREQ("1 byte", pathHashLabel(7));
  EXPECT_NE(nullptr, strstr(PATH_HASH_INFO, "1 byte is safest"));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
