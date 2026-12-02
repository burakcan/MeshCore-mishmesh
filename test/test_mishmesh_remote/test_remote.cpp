#include <gtest/gtest.h>
#include <string.h>
#include "FakeContactsService.h"
#include <mishmesh/core/Duration.h>
#include <mishmesh/core/RemoteAcl.h>
#include <mishmesh/core/RemoteCatalog.h>
#include <mishmesh/core/RemoteCommand.h>
#include <mishmesh/core/RemoteRadio.h>
#include <mishmesh/core/RemoteRegions.h>

using namespace mishmesh;

namespace {
const uint8_t PK[6] = {'R', 'E', 'P', '0', '0', '1'};

RemoteRadio loadedRadio(FakeContactsService& svc) {
  RemoteRadio r;
  r.begin(&svc, PK, 0);
  svc.simulateCliReply(PK, "> 869.525,250,11,5");
  r.poll(1);
  svc.simulateCliReply(PK, "> 22");
  r.poll(2);
  return r;
}

RemoteRegions loadedRegions(FakeContactsService& svc) {
  RemoteRegions r;
  r.begin(&svc, PK, 0);
  svc.simulateCliReply(PK, "eu,#nl");
  r.poll(1);
  svc.simulateCliReply(PK, "us");
  r.poll(2);
  return r;
}
}  // namespace

TEST(RemoteRadio, LoadsBothReplies) {
  FakeContactsService svc;
  RemoteRadio r = loadedRadio(svc);
  EXPECT_EQ(RemoteRadio::Phase::Ready, r.phase());
  EXPECT_FALSE(r.loadFailed());
  EXPECT_FLOAT_EQ(869.525f, r.config().freqMhz);
  EXPECT_EQ(11, r.config().sf);
  EXPECT_EQ(22, r.config().txPowerDbm);
  EXPECT_FALSE(r.dirty());
}

TEST(RemoteRadio, SavesOnlyWhatChanged) {
  FakeContactsService svc;
  RemoteRadio r = loadedRadio(svc);
  r.setTxPower(50);
  r.save(3);
  EXPECT_EQ("set tx 30", svc.lastCli);
  svc.simulateCliReply(PK, "OK");
  r.poll(4);
  EXPECT_FALSE(r.dirty());
  EXPECT_FALSE(r.needsReboot());
}

TEST(RemoteRadio, SavesRadioThenTx) {
  FakeContactsService svc;
  RemoteRadio r = loadedRadio(svc);
  r.setSf(9);
  r.setTxPower(10);
  r.save(3);
  EXPECT_EQ("set radio 869.525 250 9 5", svc.lastCli);
  svc.simulateCliReply(PK, "OK - reboot to apply");
  r.poll(4);
  EXPECT_EQ("set tx 10", svc.lastCli);
  EXPECT_EQ(RemoteRadio::Phase::Saving, r.phase());
  svc.simulateCliReply(PK, "OK");
  r.poll(5);
  EXPECT_TRUE(r.needsReboot());
  EXPECT_FALSE(r.dirty());
}

TEST(RemoteRadio, RejectedSaveStaysDirty) {
  FakeContactsService svc;
  RemoteRadio r = loadedRadio(svc);
  r.setCr(8);
  r.save(3);
  svc.simulateCliReply(PK, "Error, invalid radio params");
  r.poll(4);
  EXPECT_TRUE(r.saveFailed());
  EXPECT_TRUE(r.dirty());
}

TEST(RemoteRadio, SilenceEndsLoadingAsFailed) {
  FakeContactsService svc;
  RemoteRadio r;
  r.begin(&svc, PK, 0);
  r.poll(20001);
  EXPECT_EQ("get tx", svc.lastCli);
  r.poll(40002);
  EXPECT_EQ(RemoteRadio::Phase::Ready, r.phase());
  EXPECT_TRUE(r.loadFailed());
}

TEST(RemoteRegions, ListsAllowedThenDenied) {
  FakeContactsService svc;
  RemoteRegions r = loadedRegions(svc);
  ASSERT_EQ(3, r.count());
  EXPECT_STREQ("#nl", r.name(1));
  EXPECT_TRUE(r.allowed(1));
  EXPECT_STREQ("us", r.name(2));
  EXPECT_FALSE(r.allowed(2));
}

TEST(RemoteRegions, NoneIsEmpty) {
  FakeContactsService svc;
  RemoteRegions r;
  r.begin(&svc, PK, 0);
  svc.simulateCliReply(PK, "-none-");
  r.poll(1);
  svc.simulateCliReply(PK, "-none-");
  r.poll(2);
  EXPECT_EQ(0, r.count());
  EXPECT_EQ(RemoteRegions::Phase::Ready, r.phase());
}

TEST(RemoteRegions, ToggleIsUnsavedUntilSaved) {
  FakeContactsService svc;
  RemoteRegions r = loadedRegions(svc);
  r.toggle(2, 3);
  EXPECT_EQ("region allowf us", svc.lastCli);
  svc.simulateCliReply(PK, "OK");
  r.poll(4);
  EXPECT_TRUE(r.allowed(2));
  EXPECT_TRUE(r.unsaved());
  r.save(5);
  svc.simulateCliReply(PK, "OK");
  r.poll(6);
  EXPECT_FALSE(r.unsaved());
  EXPECT_TRUE(r.takeSaved());
  EXPECT_FALSE(r.takeSaved());
}

TEST(RemoteRegions, RefusedToggleKeepsStateAndReason) {
  FakeContactsService svc;
  RemoteRegions r = loadedRegions(svc);
  r.toggle(0, 3);
  svc.simulateCliReply(PK, "Err - unknown region");
  r.poll(4);
  EXPECT_TRUE(r.allowed(0));
  EXPECT_STREQ("Err - unknown region", r.error());
  EXPECT_FALSE(r.unsaved());
}

TEST(RemoteAcl, ChangingALevelRefetchesTheList) {
  FakeContactsService svc;
  RemoteAcl a;
  a.begin(&svc, PK, 0);
  AccessListView v = {};
  v.valid = true;
  v.count = 1;
  memcpy(v.entries[0].pubkey, "\xAA\xBB\xCC\xDD\xEE\xFF", 6);
  v.entries[0].perms = 3;
  svc.simulateAccessList(PK, v);
  a.poll(1);
  ASSERT_EQ(RemoteAcl::Phase::Ready, a.phase());
  ASSERT_EQ(1, a.list().count);
  EXPECT_EQ(2, aclLevelOf(a.list().entries[0].perms));

  a.setPerms(a.list().entries[0].pubkey, aclLevelPerms(3), 2);
  EXPECT_EQ("setperm aabbccddeeff 0", svc.lastCli);
  svc.simulateCliReply(PK, "OK");
  a.poll(3);
  EXPECT_EQ(RemoteAcl::Phase::Loading, a.phase());
  v.count = 0;
  svc.simulateAccessList(PK, v);
  a.poll(4);
  EXPECT_EQ(0, a.list().count);
}

TEST(RemoteCatalog, SectionsFitTheSharedLimits) {
  for (int i = 0; i < remoteSectionCount(); i++) {
    const RemoteSection& s = remoteSection(i);
    EXPECT_LE(s.fieldCount, REMOTE_FIELDS_MAX);
    EXPECT_EQ(s.kind == RemoteSection::Fields, s.fields != nullptr) << s.label;
  }
}

TEST(RemoteCatalog, ClampsNumbersOnly) {
  SettingFieldDef num = {"n", nullptr, nullptr, SettingFieldDef::Number, 60, 240};
  SettingFieldDef flt = {"f", nullptr, nullptr, SettingFieldDef::Float, 0, 0};
  char v[16] = "5";
  clampRemoteValue(num, v, sizeof(v));
  EXPECT_STREQ("60", v);
  strcpy(v, "999");
  clampRemoteValue(num, v, sizeof(v));
  EXPECT_STREQ("240", v);
  strcpy(v, "37.75");
  clampRemoteValue(flt, v, sizeof(v));
  EXPECT_STREQ("37.75", v);
}

TEST(Duration, PicksTheUnit) {
  char b[16];
  formatDuration(b, sizeof(b), 12);
  EXPECT_STREQ("12s", b);
  formatDuration(b, sizeof(b), 300);
  EXPECT_STREQ("5m", b);
  formatDuration(b, sizeof(b), 3720);
  EXPECT_STREQ("1h2m", b);
  formatDuration(b, sizeof(b), 912345);
  EXPECT_STREQ("10d13h", b);
}

TEST(RemoteCommand, ReportsTheReplyOnce) {
  FakeContactsService svc;
  RemoteCommand c;
  c.send(&svc, PK, "ver", 0);
  EXPECT_TRUE(c.busy());
  EXPECT_EQ("ver", svc.lastCli);
  EXPECT_EQ(RemoteCommand::State::Waiting, c.poll(1));
  svc.simulateCliReply(PK, "v1.17.0");
  EXPECT_EQ(RemoteCommand::State::Replied, c.poll(2));
  EXPECT_STREQ("v1.17.0", c.reply());
  EXPECT_EQ(RemoteCommand::State::Idle, c.poll(3));
  EXPECT_FALSE(c.busy());
}

TEST(RemoteCommand, IgnoresAnotherContactsReply) {
  const uint8_t other[6] = {9, 9, 9, 9, 9, 9};
  FakeContactsService svc;
  RemoteCommand c;
  c.send(&svc, PK, "ver", 0);
  svc.simulateCliReply(other, "OK");
  EXPECT_EQ(RemoteCommand::State::Waiting, c.poll(1));
}

TEST(RemoteCommand, GivesUp) {
  FakeContactsService svc;
  RemoteCommand c;
  c.send(&svc, PK, "ver", 100);
  EXPECT_EQ(RemoteCommand::State::Waiting, c.poll(100 + RemoteCommand::TIMEOUT_MS - 1));
  EXPECT_EQ(RemoteCommand::State::NoReply, c.poll(100 + RemoteCommand::TIMEOUT_MS + 1));
  EXPECT_FALSE(c.busy());
}

TEST(Neighbors, ParsesWholeLines) {
  RemoteNeighbor n[4];
  ASSERT_EQ(2, parseNeighbors("A1B2C3D4:75:29\n11223344:4210:-14\n9988", n, 4));
  EXPECT_EQ(0xA1, n[0].key[0]);
  EXPECT_EQ(75u, n[0].secsAgo);
  EXPECT_EQ(29, n[0].snrX4);
  EXPECT_EQ(-14, n[1].snrX4);
  EXPECT_EQ(1, parseNeighbors("A1B2C3D4:75:29\n11223344:4210:-14", n, 1));
  EXPECT_EQ(0, parseNeighbors("-none-", n, 4));
}

int main(int argc, char** argv) { ::testing::InitGoogleTest(&argc, argv); return RUN_ALL_TESTS(); }
