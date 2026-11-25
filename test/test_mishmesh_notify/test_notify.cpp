#include <gtest/gtest.h>
#include <mishmesh/core/MsgNotify.h>

using namespace mishmesh;

TEST(MsgAlert, OffAndAllowedWakes) {
  EXPECT_EQ(MsgAlert::WakeAndBanner, msgAlertFor(false, true, true));
  EXPECT_EQ(MsgAlert::WakeAndBanner, msgAlertFor(false, true, false));
}

TEST(MsgAlert, OffAndBlockedStaysDark) {
  EXPECT_EQ(MsgAlert::None, msgAlertFor(false, false, true));
  EXPECT_EQ(MsgAlert::None, msgAlertFor(false, false, false));
}

TEST(MsgAlert, OnAtHomeBanners) {
  EXPECT_EQ(MsgAlert::Banner, msgAlertFor(true, true, true));
  EXPECT_EQ(MsgAlert::Banner, msgAlertFor(true, false, true));
}

TEST(MsgAlert, OnElsewhereBubbles) {
  EXPECT_EQ(MsgAlert::Bubble, msgAlertFor(true, true, false));
  EXPECT_EQ(MsgAlert::Bubble, msgAlertFor(true, false, false));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
