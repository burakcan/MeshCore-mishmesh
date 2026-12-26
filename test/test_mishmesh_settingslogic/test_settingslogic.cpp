#include <gtest/gtest.h>
#include <cstring>
#include <mishmesh/core/ChatSettings.h>
#include <mishmesh/core/MessagesSettings.h>
#include <mishmesh/core/SoundChoices.h>
#include <mishmesh/sound/Sounds.h>

using namespace mishmesh;

TEST(SettingsLogic, ChatActionsOrder) {
  ChatActions dm{false};
  ASSERT_EQ(5, dm.count());
  EXPECT_STREQ("Region", dm.label(0));
  EXPECT_STREQ("Notifications", dm.label(1));
  EXPECT_STREQ("Clear chat", dm.label(2));
  EXPECT_STREQ("Mark unread", dm.label(3));
  EXPECT_STREQ("Delete chat", dm.label(4));
  ChatActions ch{true};
  ASSERT_EQ(6, ch.count());
  EXPECT_EQ(ChatActions::Share, ch.at(2));
  EXPECT_STREQ("Share", ch.label(2));
  ChatActions list(true, true);
  ASSERT_EQ(7, list.count());
  EXPECT_STREQ("Mark all read", list.label(5));
  EXPECT_STREQ("Delete chat", list.label(6));
}

TEST(SettingsLogic, NotifyLevels) {
  ASSERT_EQ(3, notifyLevelCount(true));
  ASSERT_EQ(2, notifyLevelCount(false));
  EXPECT_EQ(NotifyLevel::MentionsOnly, notifyLevelAt(true, 1));
  EXPECT_EQ(NotifyLevel::Mute, notifyLevelAt(false, 1));
  EXPECT_STREQ("Mentions only", notifyLevelLabel(NotifyLevel::MentionsOnly));
  EXPECT_EQ(1, notifyLevelRow(false, NotifyLevel::Mute));
  EXPECT_EQ(2, notifyLevelRow(true, NotifyLevel::Mute));
  EXPECT_STREQ("Default", wakeOverrideLabel(wakeOverrideAt(0)));
  EXPECT_STREQ("On", wakeOverrideLabel(wakeOverrideAt(1)));
  EXPECT_STREQ("Off", wakeOverrideLabel(wakeOverrideAt(2)));
}

TEST(SettingsLogic, SoundChoicesRoundTrip) {
  int tones = sound::notifyToneCount();
  SoundChoices chat{SoundChoices::Chat, true};
  ASSERT_EQ(tones + 2, chat.count());
  EXPECT_STREQ("Default", chat.label(0));
  EXPECT_STREQ("Silent", chat.label(chat.count() - 1));
  SoundChoices global{SoundChoices::Global, false};
  ASSERT_EQ(tones + 1, global.count());
  EXPECT_STREQ("Silent", global.label(global.count() - 1));
  for (const SoundChoices& s : {chat, global})
    for (int r = 0; r < s.count(); r++) EXPECT_EQ(r, s.rowOf(s.encodedAt(r)));
  SoundChoices clock{SoundChoices::Clock, true};
  EXPECT_EQ(sound::clockToneCount(), clock.count());
}

TEST(SettingsLogic, RepeatLabels) {
  char buf[12];
  repeatIntervalLabel(0, buf, sizeof(buf));
  EXPECT_STREQ("Off", buf);
  repeatIntervalLabel(5, buf, sizeof(buf));
  EXPECT_STREQ("5 min", buf);
  repeatStopLabel(60, buf, sizeof(buf));
  EXPECT_STREQ("1 hour", buf);
  repeatStopLabel(0, buf, sizeof(buf));
  EXPECT_STREQ("Never", buf);
  EXPECT_EQ(7, REPEAT_EVERY_COUNT);
  EXPECT_EQ(5, REPEAT_STOP_COUNT);
  EXPECT_EQ(30, REPEAT_EVERY[6]);
  EXPECT_EQ(0, REPEAT_STOP[4]);
}

TEST(SettingsLogic, ShareUri) {
  char buf[160];
  channelShareUri("#test chan", "00FF", buf, sizeof(buf));
  EXPECT_STREQ("meshcore://channel/add?name=%23test%20chan&secret=00FF", buf);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
