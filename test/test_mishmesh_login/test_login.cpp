#include <gtest/gtest.h>
#include <map>
#include <string>
#include <string.h>
#include "FakeContactsService.h"
#include "FakeMessagesService.h"
#include <mishmesh/core/NewChat.h>
#include <mishmesh/core/ServerLogin.h>

using namespace mishmesh;
using State = ServerLogin::State;

namespace {
struct MemStorage : AppletStorage {
  std::map<std::string, std::string> blobs;
  uint8_t load(const char* key, uint8_t* dst, uint8_t cap) override {
    auto it = blobs.find(key);
    if (it == blobs.end()) return 0;
    uint8_t n = it->second.size() < cap ? it->second.size() : cap;
    memcpy(dst, it->second.data(), n);
    return n;
  }
  bool save(const char* key, const uint8_t* src, uint8_t len) override {
    blobs[key] = std::string((const char*)src, len);
    return true;
  }
};

const uint8_t PK[PUBKEY_LEN] = {0x01, 0x02, 0x03, 0x04, 0x05, 0xab};
}  // namespace

TEST(ServerLogin, AsksWhenNothingIsSaved) {
  FakeContactsService svc;
  MemStorage st;
  ServerLogin l;
  l.target(&svc, &st, PK, ContactKind::Repeater);
  EXPECT_EQ(State::NeedPassword, l.start(0));
}

TEST(ServerLogin, TypedPasswordLogsInAndCanBeRemembered) {
  FakeContactsService svc;
  MemStorage st;
  ServerLogin l;
  l.target(&svc, &st, PK, ContactKind::Repeater);
  l.start(0);
  l.submit("secret", 10);
  EXPECT_EQ(State::Waiting, l.poll(20));
  svc.loginOk = true;
  svc.loginSeqVal++;
  EXPECT_EQ(State::LoggedIn, l.poll(30));
  ASSERT_TRUE(l.canRemember());
  l.remember();
  EXPECT_EQ("secret", st.blobs["repw0102030405ab"]);
}

TEST(ServerLogin, SavedPasswordIsUsedAndNotOfferedAgain) {
  FakeContactsService svc;
  MemStorage st;
  st.blobs["rmpw0102030405ab"] = "hello";
  ServerLogin l;
  l.target(&svc, &st, PK, ContactKind::Room);
  EXPECT_EQ(State::Waiting, l.start(0));
  EXPECT_EQ("hello", svc.lastLoginPw);
  EXPECT_FALSE(l.canRemember());
}

TEST(ServerLogin, RejectionAllowsAnotherTry) {
  FakeContactsService svc;
  ServerLogin l;
  l.target(&svc, nullptr, PK, ContactKind::Room);
  l.start(0);
  l.submit("bad", 0);
  svc.loginSeqVal++;
  EXPECT_EQ(State::Rejected, l.poll(1));
  l.submit("good", 2);
  EXPECT_EQ(State::Waiting, l.poll(3));
}

TEST(ServerLogin, TimesOut) {
  FakeContactsService svc;
  ServerLogin l;
  l.target(&svc, nullptr, PK, ContactKind::Room);
  l.submit("x", 100);
  EXPECT_EQ(State::Waiting, l.poll(100 + ServerLogin::TIMEOUT_MS));
  EXPECT_EQ(State::NoReply, l.poll(101 + ServerLogin::TIMEOUT_MS));
}

TEST(NewChat, PublicIsOfferedOnlyUntilJoined) {
  FakeMessagesService svc;
  svc.publicJoined = false;
  ASSERT_EQ(5, newChatActionCount(&svc));
  EXPECT_EQ(NewChatAction::JoinPublic, newChatActionAt(&svc, 3));
  EXPECT_EQ(NewChatAction::JoinHashtag, newChatActionAt(&svc, 4));
  svc.publicJoined = true;
  ASSERT_EQ(4, newChatActionCount(&svc));
  EXPECT_EQ(NewChatAction::JoinPrivate, newChatActionAt(&svc, 2));
  EXPECT_EQ(NewChatAction::JoinHashtag, newChatActionAt(&svc, 3));
}

TEST(NewChat, ChannelKeyIs32HexDigits) {
  EXPECT_TRUE(isChannelKeyHex("00112233445566778899aabbCCDDEEFF"));
  EXPECT_FALSE(isChannelKeyHex("00112233445566778899aabbCCDDEEF"));
  EXPECT_FALSE(isChannelKeyHex("00112233445566778899aabbCCDDEEFG"));
  EXPECT_FALSE(isChannelKeyHex(""));
}

int main(int argc, char** argv) { ::testing::InitGoogleTest(&argc, argv); return RUN_ALL_TESTS(); }
