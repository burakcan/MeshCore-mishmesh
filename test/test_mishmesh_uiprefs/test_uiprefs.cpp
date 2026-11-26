#include <gtest/gtest.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/AppletRegistry.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/Canvas.h>

#include <map>
#include <string>
#include <vector>

using namespace mishmesh;

namespace {

// In-memory AppletStorage (mirrors the adapter's key->blob contract).
struct MemStorage : AppletStorage {
  std::map<std::string, std::vector<uint8_t>> kv;
  uint8_t load(const char* key, uint8_t* dst, uint8_t cap) override {
    auto it = kv.find(key);
    if (it == kv.end()) return 0;
    uint8_t n = (uint8_t)std::min<size_t>(cap, it->second.size());
    memcpy(dst, it->second.data(), n);
    return n;
  }
  bool save(const char* key, const uint8_t* src, uint8_t len) override {
    kv[key] = std::vector<uint8_t>(src, src + len);
    return true;
  }
};

struct NullApplet : Applet {
  NullApplet() : Applet("null") {}
  int onRender(Canvas&) override { return 1000; }
};

NullApplet a1, a2, a3;
AppletRegistration r1{&a1, "Contacts", 0, Placement::AppMenu, 1, nullptr};
AppletRegistration r2{&a2, "Messages", 0, Placement::AppMenu, 0, nullptr};
AppletRegistration r3{&a3, "Hidden",   0, Placement::LaunchOnly, 2, nullptr};

void primeRegistry() {
  resetRegistry();
  registerApplet(&r1);
  registerApplet(&r2);
  registerApplet(&r3);
}

}  // namespace

TEST(UiPrefs, DefaultsWithoutStorage) {
  primeRegistry();
  uiPrefs().resetForTest();
  uiPrefs().begin(nullptr);
  EXPECT_EQ(UiPrefs::BattMode::Gauge, uiPrefs().battMode());
  EXPECT_EQ(100, uiPrefs().battCalPercent());
  EXPECT_STREQ("Contacts", uiPrefs().quickActionLabel(UiPrefs::SLOT_LEFT));
  EXPECT_STREQ("Messages", uiPrefs().quickActionLabel(UiPrefs::SLOT_RIGHT));
  ASSERT_NE(nullptr, uiPrefs().quickAction(UiPrefs::SLOT_LEFT));
  EXPECT_EQ(&a1, uiPrefs().quickAction(UiPrefs::SLOT_LEFT)->applet);
}

TEST(UiPrefs, PersistsAndReloads) {
  primeRegistry();
  MemStorage mem;
  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);
  uiPrefs().setBattMode(UiPrefs::BattMode::Voltage);
  uiPrefs().setBattCalPercent(112);
  uiPrefs().setQuickAction(UiPrefs::SLOT_RIGHT, "Contacts");

  uiPrefs().resetForTest();          // simulate reboot
  uiPrefs().begin(&mem);
  EXPECT_EQ(UiPrefs::BattMode::Voltage, uiPrefs().battMode());
  EXPECT_EQ(112, uiPrefs().battCalPercent());
  EXPECT_STREQ("Contacts", uiPrefs().quickActionLabel(UiPrefs::SLOT_RIGHT));
  EXPECT_EQ(&a1, uiPrefs().quickAction(UiPrefs::SLOT_RIGHT)->applet);
}

TEST(UiPrefs, CalibrationClampsToRange) {
  primeRegistry();
  MemStorage mem;
  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);
  uiPrefs().setBattCalPercent(5);      // below floor
  EXPECT_EQ(50, uiPrefs().battCalPercent());
  uiPrefs().setBattCalPercent(999);    // above ceiling
  EXPECT_EQ(150, uiPrefs().battCalPercent());

  uiPrefs().resetForTest();            // simulate reboot
  uiPrefs().begin(&mem);
  EXPECT_EQ(150, uiPrefs().battCalPercent());
}

TEST(UiPrefs, DarkModePersists) {
  primeRegistry();
  MemStorage mem;
  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);
  EXPECT_TRUE(uiPrefs().darkMode());                // dark is the default
  uiPrefs().setDarkMode(false);

  uiPrefs().resetForTest();                         // simulate reboot
  uiPrefs().begin(&mem);
  EXPECT_FALSE(uiPrefs().darkMode());
}

TEST(UiPrefs, UnknownLabelFallsBackToDefault) {
  primeRegistry();
  MemStorage mem;
  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);
  uiPrefs().setQuickAction(UiPrefs::SLOT_LEFT, "Gone applet");
  // Stored label doesn't resolve -> default slot applet.
  ASSERT_NE(nullptr, uiPrefs().quickAction(UiPrefs::SLOT_LEFT));
  EXPECT_EQ(&a1, uiPrefs().quickAction(UiPrefs::SLOT_LEFT)->applet);
}

TEST(UiPrefs, LaunchOnlyNeverResolves) {
  primeRegistry();
  MemStorage mem;
  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);
  uiPrefs().setQuickAction(UiPrefs::SLOT_LEFT, "Hidden");
  EXPECT_EQ(&a1, uiPrefs().quickAction(UiPrefs::SLOT_LEFT)->applet);  // default
}

TEST(UiPrefs, NullWhenNothingResolves) {
  resetRegistry();   // empty registry: even defaults miss
  uiPrefs().resetForTest();
  uiPrefs().begin(nullptr);
  EXPECT_EQ(nullptr, uiPrefs().quickAction(UiPrefs::SLOT_LEFT));
  EXPECT_EQ(nullptr, uiPrefs().quickAction(UiPrefs::SLOT_RIGHT));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(UiPrefs, ThemeDefaultFollowsPanel) {
  primeRegistry();
  MemStorage mem;

  uiPrefs().resetForTest();
  uiPrefs().begin(&mem);                 // OLED: light-on-black
  EXPECT_TRUE(uiPrefs().darkMode());

  uiPrefs().resetForTest();
  uiPrefs().begin(&mem, false);          // e-ink: ink-on-paper
  EXPECT_FALSE(uiPrefs().darkMode());
}

TEST(UiPrefs, StoredThemeBeatsPanelDefault) {
  primeRegistry();
  MemStorage mem;

  uiPrefs().resetForTest();
  uiPrefs().begin(&mem, false);
  uiPrefs().setDarkMode(true);

  uiPrefs().resetForTest();              // simulate reboot
  uiPrefs().begin(&mem, false);
  EXPECT_TRUE(uiPrefs().darkMode());
}

TEST(UiPrefs, TouchShortcutDefaults) {
  UiPrefs p;
  p.begin(nullptr);
  EXPECT_EQ(0, p.touchShortcut(0));
  EXPECT_EQ(1, p.touchShortcut(1));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, p.touchShortcut(2));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, p.touchShortcut(-1));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, p.touchShortcut(UiPrefs::TOUCH_SHORTCUTS));
}

TEST(UiPrefs, TouchShortcutRoundTrip) {
  MemStorage mem;
  UiPrefs a;
  a.begin(&mem);
  a.setTouchShortcut(2, 6);
  a.setTouchShortcut(0, UiPrefs::SHORTCUT_NONE);

  UiPrefs b;
  b.begin(&mem);
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, b.touchShortcut(0));
  EXPECT_EQ(1, b.touchShortcut(1));
  EXPECT_EQ(6, b.touchShortcut(2));
}

TEST(UiPrefs, TouchShortcutBadStoredId) {
  MemStorage mem;
  mem.kv["uihs"] = {9, 0xFF, 3};
  UiPrefs p;
  p.begin(&mem);
  EXPECT_EQ(0, p.touchShortcut(0));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, p.touchShortcut(1));
  EXPECT_EQ(3, p.touchShortcut(2));
}

TEST(UiPrefs, TouchShortcutResetRestoresDefaults) {
  MemStorage mem;
  UiPrefs a;
  a.begin(&mem);
  a.setTouchShortcut(0, 5);
  a.setTouchShortcut(2, 4);
  a.resetTouchShortcuts();
  EXPECT_EQ(0, a.touchShortcut(0));
  EXPECT_EQ(1, a.touchShortcut(1));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, a.touchShortcut(2));

  UiPrefs b;
  b.begin(&mem);
  EXPECT_EQ(0, b.touchShortcut(0));
  EXPECT_EQ(UiPrefs::SHORTCUT_NONE, b.touchShortcut(2));
}

TEST(UiPrefs, LockScreenDefaultsOnAndPersists) {
  MemStorage mem;
  UiPrefs a;
  a.begin(&mem);
  EXPECT_TRUE(a.lockScreen());
  a.setLockScreen(false);

  UiPrefs b;
  b.begin(&mem);
  EXPECT_FALSE(b.lockScreen());
}
