#include <gtest/gtest.h>
#include <cstring>
#include <mishmesh/core/ChatList.h>
#include "FakeMessagesService.h"

using namespace mishmesh;

namespace {
// Newest last: the store lists chats newest first.
void addChats(FakeMessagesService& svc) {
  svc.store.appendInbound(directKey((const uint8_t*)"AAAAAA"), "first", 5, 1, 1, 0, nullptr, 0);
  svc.store.appendInbound(directKey((const uint8_t*)"BBBBBB"), "second", 6, 2, 2, 0, nullptr, 0);
  svc.store.appendInbound(channelKey(3), "third", 5, 3, 3, 0, nullptr, 0);
}
}  // namespace

TEST(ChatList, RowsOwnTheirText) {
  FakeMessagesService svc;
  addChats(svc);
  ChatRow first;
  ASSERT_TRUE(chatRowAt(svc, 0, first));
  std::string name = first.name, preview = first.preview;
  ChatRow other;
  ASSERT_TRUE(chatRowAt(svc, 1, other));
  ASSERT_TRUE(chatRowAt(svc, 2, other));
  EXPECT_EQ(name, first.name);
  EXPECT_EQ(preview, first.preview);
  EXPECT_STRNE(first.name, other.name);
}

TEST(ChatList, RowCarriesPreviewAndCounts) {
  FakeMessagesService svc;
  addChats(svc);
  ChatRow r;
  ASSERT_TRUE(chatRowAt(svc, 0, r));
  EXPECT_TRUE(r.isChannel);
  EXPECT_STREQ("third", r.preview);
  EXPECT_EQ(1, r.unread);
}

TEST(ChatList, RowOutOfRangeIsFalse) {
  FakeMessagesService svc;
  ChatRow r;
  EXPECT_FALSE(chatRowAt(svc, 0, r));
}

TEST(ChatList, FindChatByKey) {
  FakeMessagesService svc;
  addChats(svc);
  ChatRow r;
  ASSERT_TRUE(findChat(svc, directKey((const uint8_t*)"AAAAAA"), r));
  EXPECT_STREQ("first", r.preview);
}

TEST(ChatList, FindChatMissingReturnsFalse) {
  FakeMessagesService svc;
  addChats(svc);
  ChatRow r;
  EXPECT_FALSE(findChat(svc, channelKey(9), r));
}

TEST(ChatList, FirstNotifiableUnreadSkipsMuted) {
  FakeMessagesService svc;
  addChats(svc);
  ChatRow r;
  EXPECT_EQ(-1, firstNotifiableUnread(svc, r));
  svc.store.markNotifiable(directKey((const uint8_t*)"BBBBBB"));
  EXPECT_EQ(1, firstNotifiableUnread(svc, r));
  EXPECT_STREQ("second", r.preview);
}

TEST(ChatList, FormatMentions) {
  char out[32];
  formatMentions("@[a] x", out, sizeof(out));
  EXPECT_STREQ("@a x", out);
  formatMentions("@[John Doe]: hi", out, sizeof(out));
  EXPECT_STREQ("@John Doe: hi", out);
  formatMentions("open @[ab", out, sizeof(out));
  EXPECT_STREQ("open @[ab", out);
  formatMentions("plain", out, sizeof(out));
  EXPECT_STREQ("plain", out);
  formatMentions("", out, sizeof(out));
  EXPECT_STREQ("", out);
}

TEST(ChatList, FormatMentionsTruncatesTerminated) {
  char out[6];
  formatMentions("@[name] long text", out, sizeof(out));
  EXPECT_STREQ("@name", out);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
