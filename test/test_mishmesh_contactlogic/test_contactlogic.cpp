#include <gtest/gtest.h>
#include <cstring>
#include <string>
#include <vector>
#include <mishmesh/core/ContactLogic.h>

using namespace mishmesh;

namespace {
struct FakeContacts : ContactsService {
  struct C { std::string name; uint8_t type; bool fav; uint8_t key[32]; };
  std::vector<C> list;
  uint32_t seq = 1;
  mutable int scans = 0;
  void add(const char* n, ContactKind k, bool fav = false) {
    C c{n, (uint8_t)k, fav, {}};
    c.key[0] = (uint8_t)list.size();
    list.push_back(c);
    seq++;
  }
  int contactCount() const override { scans++; return (int)list.size(); }
  bool contactAt(int i, ContactView& v) const override {
    if (i < 0 || i >= (int)list.size()) return false;
    v = ContactView();
    v.name = list[i].name.c_str();
    v.type = list[i].type;
    v.isFavourite = list[i].fav;
    v.pubKey = list[i].key;
    return true;
  }
  uint32_t contactsSeq() const override { return seq; }
  int countByKind(ContactKind) const override { return 0; }
  bool getByKind(ContactKind, int, ContactView&) const override { return false; }
  int countFavourites() const override { return 0; }
  bool getFavourite(int, ContactView&) const override { return false; }
  bool setFavourite(const uint8_t*, bool) override { return false; }
  bool renameContact(const uint8_t*, const char*) override { return false; }
  int countDiscovered() const override { return 0; }
  bool getDiscovered(int, ContactView&) const override { return false; }
  bool addDiscovered(const uint8_t*) override { return false; }
  bool selfLocation(int32_t&, int32_t&) const override { return false; }
  bool requestTelemetry(const uint8_t*) override { return false; }
  bool resetPath(const uint8_t*) override { return false; }
  bool clearConversation(const uint8_t*) override { return false; }
  bool deleteContact(const uint8_t*) override { return false; }
  uint32_t telemetrySeq() const override { return 0; }
  bool latestTelemetry(const uint8_t*, TelemetryView&) const override { return false; }
  bool ping(const uint8_t*) override { return false; }
  uint32_t pingSeq() const override { return 0; }
  bool latestPing(const uint8_t*, PingView&) const override { return false; }
  AutoAddConfig getAutoAdd() const override { return AutoAddConfig(); }
  void setAutoAdd(const AutoAddConfig&) override {}
  int removeNonChat() override { return 0; }
  int removeNonFavourites() override { return 0; }
  int removeAll() override { return 0; }
};

std::string labels(const ContactActions& a) {
  std::string s;
  for (int i = 0; i < a.count(); i++) s += std::string(a.label(i, false)) + "|";
  return s;
}
}  // namespace

TEST(ContactLogic, ActionsPerKind) {
  EXPECT_EQ("Send message|View details|Rename|Add to favorites|Telemetry|Permissions|Set path|Reset path|"
            "Clear conversation|Delete contact|",
            labels(ContactActions((uint8_t)ContactKind::Chat)));
  EXPECT_EQ("Manage|View details|Rename|Add to favorites|Telemetry|Permissions|Ping (0 hop)|Set path|Reset path|"
            "Delete contact|",
            labels(ContactActions((uint8_t)ContactKind::Repeater)));
  ContactActions room((uint8_t)ContactKind::Room);
  EXPECT_EQ(ContactActions::Message, room.at(0));
  EXPECT_STREQ("Remove from favorites", room.label(3, true));
}

TEST(ContactLogic, ParseHexPath) {
  uint8_t out[64];
  EXPECT_EQ(3, parseHexPath("3f,a1,bb", 1, out, sizeof(out)));
  EXPECT_EQ(0xa1, out[1]);
  EXPECT_EQ(2, parseHexPath("AA, BB", 1, out, sizeof(out)));
  EXPECT_EQ(0, parseHexPath("", 1, out, sizeof(out)));
  EXPECT_EQ(2, parseHexPath("aabb,ccdd", 2, out, sizeof(out)));
  EXPECT_EQ(-1, parseHexPath("zz", 1, out, sizeof(out)));
  EXPECT_EQ(-1, parseHexPath("aaa", 1, out, sizeof(out)));
  EXPECT_EQ(-1, parseHexPath("aa", 2, out, sizeof(out)));
  EXPECT_EQ(-1, parseHexPath("aa", 4, out, sizeof(out)));
  std::string many;
  for (int i = 0; i < 64; i++) many += "aa,";
  EXPECT_EQ(-1, parseHexPath(many.c_str(), 1, out, sizeof(out)));
  std::string max;
  for (int i = 0; i < 63; i++) max += i ? ",aa" : "aa";
  EXPECT_EQ(63, parseHexPath(max.c_str(), 1, out, sizeof(out)));
  std::string wide;
  for (int i = 0; i < 21; i++) wide += i ? ",aabbcc" : "aabbcc";
  EXPECT_EQ(21, parseHexPath(wide.c_str(), 3, out, sizeof(out)));
  wide += ",aabbcc";
  EXPECT_EQ(-1, parseHexPath(wide.c_str(), 3, out, sizeof(out)));   // 66 bytes > 64
}

TEST(ContactLogic, PathText) {
  char buf[48];
  formatPath(false, nullptr, 0, buf, sizeof(buf));
  EXPECT_STREQ("Flood", buf);
  formatPath(true, nullptr, 0, buf, sizeof(buf));
  EXPECT_STREQ("Direct", buf);
  uint8_t p[] = {0xAA, 0x12};
  formatPath(true, p, 2, buf, sizeof(buf));
  EXPECT_STREQ("2 hops via AA,12", buf);
  uint8_t p2[] = {0xAA, 0xBB};
  formatPath(true, p2, (1 << 6) | 1, buf, sizeof(buf));
  EXPECT_STREQ("1 hop via AABB", buf);
}

TEST(ContactLogic, FilterCachesUntilSeqMoves) {
  FakeContacts svc;
  svc.add("a", ContactKind::Chat, true);
  svc.add("r", ContactKind::Repeater);
  svc.add("b", ContactKind::Chat);
  ContactFilterCache f;
  f.bind(&svc);
  f.configure(ContactFilterCache::All, ContactKind::Chat);
  EXPECT_EQ(3, f.count());
  f.configure(ContactFilterCache::Kind, ContactKind::Chat);
  EXPECT_EQ(2, f.count());
  EXPECT_EQ(2, f.rawIndex(1));
  int scans = svc.scans;
  for (int i = 0; i < 50; i++) f.count();
  EXPECT_EQ(scans, svc.scans);
  f.configure(ContactFilterCache::Favourites, ContactKind::Chat);
  EXPECT_EQ(1, f.count());
  svc.add("c", ContactKind::Chat, true);
  EXPECT_EQ(2, f.count());
}

TEST(ContactLogic, SettingsRows) {
  AutoAddConfig c = AutoAddConfig();
  c.autoAddAll = true;
  c.overwriteOldest = true;
  ContactsSettingsRow rows[CONTACTS_SETTINGS_ROW_COUNT];
  int n = contactsSettingsRows(c, rows);
  ASSERT_EQ(6, n);
  EXPECT_STREQ("Auto-add all", contactsSettingsLabel(rows[0]));
  EXPECT_EQ(ContactsSettingsRow::MaxHops, rows[2]);
  c.autoAddAll = false;
  c.overwriteOldest = false;
  EXPECT_EQ(11, contactsSettingsRows(c, rows));
  char buf[12];
  maxHopsLabel(0, buf, sizeof(buf));
  EXPECT_STREQ("No limit", buf);
  maxHopsLabel(3, buf, sizeof(buf));
  EXPECT_STREQ("2 hops", buf);
}

TEST(ContactLogic, Summary) {
  char b[48];
  ContactView v = {};
  v.type = (uint8_t)ContactKind::Repeater;
  contactSummary(v, 1000, b, sizeof(b));
  EXPECT_STREQ("Repeater - flood", b);
  v.hasPath = true;
  v.hops = 2;
  v.lastAdvert = 700;
  contactSummary(v, 1000, b, sizeof(b));
  EXPECT_STREQ("Repeater - 2 hops - 5m ago", b);
  v.hops = 0;
  v.heardAt = 990;
  contactSummary(v, 1000, b, sizeof(b));
  EXPECT_STREQ("Repeater - direct - 10s ago", b);
}

TEST(ContactLogic, HeardAgoNeedsAClockAndATime) {
  ContactView v = {};
  EXPECT_EQ(-1, contactHeardAgo(v, 1000));
  v.lastAdvert = 900;
  EXPECT_EQ(100, contactHeardAgo(v, 1000));
  EXPECT_EQ(-1, contactHeardAgo(v, 0));
  EXPECT_EQ(-1, contactHeardAgo(v, 800));   // heard in the future: a clock is off
}

TEST(ContactLogic, Initials) {
  char b[12];
  nameInitials("nina t1000e", b, sizeof(b));
  EXPECT_STREQ("NT", b);
  nameInitials("Bob", b, sizeof(b));
  EXPECT_STREQ("B", b);
  nameInitials("\xC3\x96zge  k m", b, sizeof(b));
  EXPECT_STREQ("\xC3\x96K", b);
  nameInitials("", b, sizeof(b));
  EXPECT_STREQ("", b);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
