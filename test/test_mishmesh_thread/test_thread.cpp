#include <gtest/gtest.h>
#include <cstring>
#include <mishmesh/core/ThreadLogic.h>
#include "FakeMessagesService.h"

using namespace mishmesh;

namespace {
MessageView view(bool outbound, bool channel) {
  MessageView m = {};
  m.outbound = outbound;
  m.isChannel = channel;
  m.kind = !outbound ? KIND_INBOUND : channel ? KIND_OUT_CHAN : KIND_OUT_DM;
  m.senderName = "";
  m.text = "";
  return m;
}

std::string status(const MessageView& m) {
  char buf[32];
  messageStatusText(m, buf, sizeof(buf));
  return buf;
}
}  // namespace

TEST(ThreadLogic, StatusText) {
  MessageView m = view(true, true);
  EXPECT_EQ("Sent", status(m));
  m.heardCount = 3;
  EXPECT_EQ("Heard 3", status(m));
  m = view(true, false);
  m.status = ST_DELIVERED;
  m.tripTimeMs = 1234;
  EXPECT_EQ("Delivered 1.2s", status(m));
  m.status = ST_FAILED;
  EXPECT_EQ("Failed", status(m));
  m.status = ST_PENDING;
  m.retryAttempt = 2;
  EXPECT_EQ("Retrying 2/5", status(m));
  m.retryAttempt = 0;
  EXPECT_EQ("Sent", status(m));
}

TEST(ThreadLogic, FirstUnreadSkipsOutbound) {
  FakeMessagesService svc;
  ConvoKey k = channelKey(1);
  svc.store.appendInbound(k, "a", 1, 1, 1, 0, nullptr, 0);
  svc.store.appendInbound(k, "b", 1, 2, 2, 0, nullptr, 0);
  svc.store.appendOutboundChannel(k, "me", 2, 0, 0);
  svc.store.appendInbound(k, "c", 1, 3, 3, 0, nullptr, 0);
  int n = svc.messageCount(k);
  ASSERT_EQ(4, n);
  EXPECT_EQ(-1, firstUnreadIndex(svc, k, 0, n));
  EXPECT_EQ(3, firstUnreadIndex(svc, k, 1, n));
  EXPECT_EQ(1, firstUnreadIndex(svc, k, 2, n));
  EXPECT_EQ(0, firstUnreadIndex(svc, k, 9, n));
}

TEST(ThreadLogic, ActionsOrderAndLabels) {
  MsgActions a = MsgActions::forMessage(view(false, false));
  ASSERT_EQ(3, a.count());   // inbound always has a path view
  EXPECT_EQ(MsgActions::Reply, a.at(0));
  EXPECT_EQ(MsgActions::Delete, a.at(1));
  EXPECT_STREQ("View Path", a.label(2));

  MessageView m = view(true, false);
  m.status = ST_FAILED;
  a = MsgActions::forMessage(m);
  ASSERT_EQ(3, a.count());
  EXPECT_EQ(MsgActions::Resend, a.at(1));
  EXPECT_EQ(MsgActions::Delete, a.at(2));

  m.status = ST_DELIVERED;
  EXPECT_EQ(2, MsgActions::forMessage(m).count());

  m = view(true, true);
  a = MsgActions::forMessage(m);
  ASSERT_EQ(4, a.count());   // nobody repeated it yet: offer Resend
  EXPECT_STREQ("Heard Repeats", a.label(3));
  m.heardCount = 2;
  EXPECT_EQ(3, MsgActions::forMessage(m).count());
}

TEST(ThreadLogic, ReplySeed) {
  MessageView m = view(false, true);
  m.senderName = "Rob";
  char buf[48];
  replySeed(channelKey(2), m, buf, sizeof(buf));
  EXPECT_STREQ("@[Rob] ", buf);
  replySeed(directKey((const uint8_t*)"AAAAAA"), view(false, false), buf, sizeof(buf));
  EXPECT_STREQ("", buf);
}

TEST(ThreadLogic, BodyLimit) {
  EXPECT_EQ(153, bodyLimit(channelKey(0), "CF-L2"));
  EXPECT_EQ(160, bodyLimit(directKey((const uint8_t*)"AAAAAA"), "CF-L2"));
  EXPECT_EQ(158, bodyLimit(channelKey(0), nullptr));
}

TEST(ThreadLogic, Utf8FitStopsOnWholeLetters) {
  EXPECT_EQ(2, utf8FitLen("ab\xC3\xA7", 3));
  EXPECT_EQ(4, utf8FitLen("ab\xC3\xA7", 4));
  EXPECT_EQ(2, utf8FitLen("ab", 10));
  EXPECT_EQ(0, utf8FitLen("\xD0\x96", 1));
}

TEST(ThreadLogic, HopLabelResolvesOrHex) {
  FakeMessagesService svc;
  char buf[34];
  uint8_t known[1] = {0xAA};
  hopLabel(svc, known, 1, buf, sizeof(buf));
  EXPECT_STREQ("Alice", buf);
  uint8_t unknown[2] = {0x12, 0xEF};
  hopLabel(svc, unknown, 2, buf, sizeof(buf));
  EXPECT_STREQ("12EF", buf);
}

TEST(ThreadLogic, PathTitle) {
  char buf[24];
  MessageView m = view(false, false);
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Direct", buf);
  m.hops = 1;
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Path: 1 hop", buf);
  m.hops = 3;
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Path: 3 hops", buf);
  m = view(true, true);
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Heard repeats", buf);
  m.heardCount = 1;
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Heard 1 time", buf);
  m.heardCount = 4;
  pathTitle(m, buf, sizeof(buf));
  EXPECT_STREQ("Heard 4 times", buf);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
