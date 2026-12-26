#include <gtest/gtest.h>
#include <mishmesh/applets/settings/KeyboardSettingsPanel.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/Toggle.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/text/Fonts.h>
#include <mishmesh/core/SettingsPanel.h>
#include <mishmesh/applets/settings/AdvertSettingsPanel.h>
#include <mishmesh/applets/settings/BatterySettingsPanel.h>
#include "FakeDisplayDriver.h"
using namespace mishmesh;

namespace {
// Minimal concrete panel proving the interface is usable through a base pointer.
class StubPanel : public mishmesh::SettingsPanel {
public:
  int begins = 0; int inputs = 0;
  const char* title() const override { return "Stub"; }
  void begin(mishmesh::AppletContext&) override { begins++; }
  int  renderBody(mishmesh::Canvas&, int, int, int, int) override { return 500; }
  bool onInput(mishmesh::InputEvent) override { inputs++; return true; }
};

struct ValModel : ListModel {
  int count() const override { return 2; }
  const char* label(int i) const override { return i == 0 ? "Users" : "Rooms"; }
  const char* value(int i) const override { return i == 0 ? "ON" : "OFF"; }
};
struct ToggleModel : ListModel {
  int count() const override { return 2; }
  const char* label(int i) const override { return i == 0 ? "Users" : "Rooms"; }
  bool isToggle(int) const override { return true; }
  bool toggleState(int i) const override { return i == 0; }
};
}

TEST(ListMenuMarquee, NeedsAnimationOnlyWhenSelectedOverflows) {
  struct LongModel : ListModel {
    int count() const override { return 1; }
    const char* label(int) const override { return "A very long contact name that overflows"; }
  };
  struct ShortModel : ListModel {
    int count() const override { return 1; }
    const char* label(int) const override { return "Bob"; }
  };
  FakeDisplayDriver d; Canvas c(&d);
  LongModel lm; ListMenu m1; m1.setModel(&lm);
  m1.draw(c, 0, 0, 64, 14);          // narrow box -> selected row 0 overflows
  EXPECT_TRUE(m1.needsAnimation());
  ShortModel sm; ListMenu m2; m2.setModel(&sm);
  m2.draw(c, 0, 0, 128, 14);
  EXPECT_FALSE(m2.needsAnimation());
}

TEST(ListMenuToggle, DrawsTogglePillRows) {
  FakeDisplayDriver d;
  Canvas c(&d);
  ToggleModel m;
  ListMenu menu;
  menu.setModel(&m);
  menu.draw(c, 0, 0, 128, 48);   // selected row 0 renders an ON pill in DARK on its LIGHT bar
  EXPECT_GT(d.fills.size(), 0u);
}

TEST(ListMenuValue, DrawsValueColumn) {
  FakeDisplayDriver d;
  Canvas c(&d);
  ValModel m;
  ListMenu menu;
  menu.setModel(&m);
  menu.draw(c, 0, 0, 128, 48);
  // "ON"/"OFF" rendered => some glyph pixel runs beyond the label area.
  EXPECT_GT(d.fills.size(), 0u);
}

TEST(ListMenuValue, DrawsMoreFillsWithValue) {
  struct NullModel : ListModel {
    int count() const override { return 2; }
    const char* label(int i) const override { return i == 0 ? "Users" : "Rooms"; }
  };
  FakeDisplayDriver d_null, d_val;
  Canvas c_null(&d_null), c_val(&d_val);
  NullModel nm;  ValModel vm;
  ListMenu menu_null, menu_val;
  menu_null.setModel(&nm);  menu_val.setModel(&vm);
  menu_null.draw(c_null, 0, 0, 128, 48);
  menu_val.draw(c_val,  0, 0, 128, 48);
  EXPECT_GT(d_val.fills.size(), d_null.fills.size());
}

TEST(Toggle, StateText) {
  EXPECT_STREQ("ON", mishmesh::Toggle::stateText(true));
  EXPECT_STREQ("OFF", mishmesh::Toggle::stateText(false));
}

TEST(Toggle, DrawsPill) {
  FakeDisplayDriver d;
  Canvas c(&d);
  Toggle t;
  t.setOn(true);
  t.draw(c, 100, 0, 28, 12);
  EXPECT_GT(d.fills.size(), 0u);     // pill background/border + text
}

TEST(SettingsPanel, DefaultsAndDispatchThroughBasePointer) {
  StubPanel stub;
  mishmesh::SettingsPanel* p = &stub;
  EXPECT_STREQ("Stub", p->title());
  EXPECT_FALSE(p->modalActive());          // base default
  mishmesh::AppletContext ctx;
  p->begin(ctx);
  EXPECT_EQ(1, stub.begins);
  EXPECT_TRUE(p->onInput(mishmesh::InputEvent::Select));
  EXPECT_EQ(1, stub.inputs);
}

namespace {
class FakeShareApp : public mishmesh::AppServices {
public:
  bool share = false;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  bool shareLocationInAdvert() const override { return share; }
  void setShareLocationInAdvert(bool v) override { share = v; }
};
}  // namespace

TEST(AdvertSettingsPanel, SelectTogglesShareLocation) {
  FakeShareApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::AdvertSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Advert", panel.title());

  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));  // row 0=DeviceName -> row 1=SharePosition
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(app.share);                       // off -> on
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_FALSE(app.share);                       // on -> off

  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  panel.renderBody(c, 0, 0, 128, 50);
  EXPECT_GT(d.fills.size(), 0u);                 // toggle pill drawn
}

TEST(AdvertSettingsPanel, SingletonIsStable) {
  EXPECT_EQ(&mishmesh::advertSettings(), &mishmesh::advertSettings());
}

#include <mishmesh/applets/settings/MessagesSettingsPanel.h>
#include "FakeMessagesService.h"

TEST(MessagesSettingsPanel, TogglesAndAcksStepper) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::MessagesSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Messages", panel.title());

  // Row 0 = Auto retry: Select flips it on.
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(svc.getMessagesConfig().autoRetry);

  // Row 1 = Auto reset path.
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(svc.getMessagesConfig().autoResetPath);

  // Row 2 = Direct acks: Select opens the stepper modal.
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(panel.modalActive());
  // Bump 1 -> 2 and confirm.
  panel.onInput(mishmesh::InputEvent::NavRight);
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_FALSE(panel.modalActive());
  EXPECT_EQ(2, svc.getMessagesConfig().directAcks);
}

TEST(MessagesSettingsPanel, OpenAtUnreadToggles) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::MessagesSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_FALSE(svc.getMessagesConfig().openAtUnread);   // default: open at the newest message
  using Row = mishmesh::MessagesSettingsPanel::Model;
  for (int i = 0; i < Row::OpenAtUnread; i++) panel.onInput(mishmesh::InputEvent::NavDown);
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(svc.getMessagesConfig().openAtUnread);
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_FALSE(svc.getMessagesConfig().openAtUnread);
}

TEST(MessagesSettingsPanel, MarksEveryChatRead) {
  FakeMessagesService svc;
  const auto bob = mishmesh::directKey((const uint8_t*)"BOBBBB");
  svc.store.appendInbound(mishmesh::directKey((const uint8_t*)"ALICE!"), "a", 1, 1, 1, 0, nullptr, 0);
  svc.store.appendInbound(bob, "b", 1, 2, 2, 0, nullptr, 0);
  svc.store.markNotifiable(bob);
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::MessagesSettingsPanel panel;
  panel.begin(ctx);
  using Row = mishmesh::MessagesSettingsPanel::Model;
  EXPECT_STREQ("2", panel.rowValueForTest(Row::MarkAllRead));
  for (int i = 0; i < Row::MarkAllRead; i++) panel.onInput(mishmesh::InputEvent::NavDown);
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_STREQ("0", panel.rowValueForTest(Row::MarkAllRead));
  EXPECT_EQ(0u, svc.totalNotifyUnread());
  EXPECT_EQ(2, svc.convoCount());
}

TEST(MessagesSettingsPanel, RepeatAlertRowShowsTheInterval) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::MessagesSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Off", panel.rowValueForTest(mishmesh::MessagesSettingsPanel::Model::RepeatAlert));

  mishmesh::MessagesConfig cfg = svc.getMessagesConfig();
  cfg.repeatMins = 5;
  svc.setMessagesConfig(cfg);
  EXPECT_STREQ("5 min", panel.rowValueForTest(mishmesh::MessagesSettingsPanel::Model::RepeatAlert));
}

#include <mishmesh/applets/settings/RepeatAlertPanel.h>

TEST(RepeatAlertPanel, DefaultsToOffAndThirtyMinuteRingOut) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::RepeatAlertPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Repeat alert", panel.title());
  EXPECT_STREQ("Off", panel.rowValueForTest(0));
  EXPECT_STREQ("30 min", panel.rowValueForTest(1));
}

TEST(RepeatAlertPanel, EveryStepperWritesTheInterval) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::RepeatAlertPanel panel;
  panel.begin(ctx);

  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));   // row 0 = Every
  EXPECT_TRUE(panel.modalActive());
  panel.onInput(mishmesh::InputEvent::NavRight);              // Off -> 1 min
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_FALSE(panel.modalActive());
  EXPECT_EQ(1, svc.getMessagesConfig().repeatMins);
  EXPECT_STREQ("1 min", panel.rowValueForTest(0));
}

TEST(RepeatAlertPanel, StopAfterStepperWritesTheRingOut) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::RepeatAlertPanel panel;
  panel.begin(ctx);

  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));  // row 1 = Stop after
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  panel.onInput(mishmesh::InputEvent::NavRight);              // 30 min -> 1 hour
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_EQ(60, svc.getMessagesConfig().repeatStopMins);
  EXPECT_STREQ("1 hour", panel.rowValueForTest(1));
}

TEST(RepeatAlertPanel, StopAfterCanBeSetToNever) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::RepeatAlertPanel panel;
  panel.begin(ctx);

  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  panel.onInput(mishmesh::InputEvent::NavRight);              // 1 hour
  panel.onInput(mishmesh::InputEvent::NavRight);              // Never
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_EQ(0, svc.getMessagesConfig().repeatStopMins);
  EXPECT_STREQ("Never", panel.rowValueForTest(1));
}

TEST(RepeatAlertPanel, BackCancelsTheStepperWithoutWriting) {
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.messages = &svc;
  mishmesh::RepeatAlertPanel panel;
  panel.begin(ctx);

  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  panel.onInput(mishmesh::InputEvent::NavRight);
  panel.onInput(mishmesh::InputEvent::Back);
  EXPECT_FALSE(panel.modalActive());
  EXPECT_EQ(0, svc.getMessagesConfig().repeatMins);
}

TEST(RepeatAlertPanel, SingletonIsStable) {
  EXPECT_EQ(&mishmesh::repeatAlertSettings(), &mishmesh::repeatAlertSettings());
}

#include <mishmesh/applets/settings/ContactsSettingsPanel.h>
#include "FakeContactsService.h"

TEST(ContactsSettingsPanel, MasterToggleWritesService) {
  FakeContactsService svc;            // default cfg.autoAddAll = true
  mishmesh::AppletContext ctx; ctx.contacts = &svc;
  mishmesh::ContactsSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Contacts", panel.title());

  // Row 0 = "Auto-add all": Select flips master off.
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::Select));
  EXPECT_FALSE(svc.getAutoAdd().autoAddAll);
}

TEST(ContactsSettingsPanel, MaxHopsStepperWritesValue) {
  FakeContactsService svc;            // autoAddAll=true -> rows: AutoAddAll(0),Overwrite(1),MaxHops(2)
  svc.cfg.overwriteOldest = true;     // hide "Notify when full" so MaxHops stays at index 2
  mishmesh::AppletContext ctx; ctx.contacts = &svc;
  mishmesh::ContactsSettingsPanel panel;
  panel.begin(ctx);

  panel.onInput(mishmesh::InputEvent::NavDown);   // -> Overwrite
  panel.onInput(mishmesh::InputEvent::NavDown);   // -> MaxHops
  panel.onInput(mishmesh::InputEvent::Select);    // open stepper
  EXPECT_TRUE(panel.modalActive());
  panel.onInput(mishmesh::InputEvent::NavRight);  // 3 -> 4
  panel.onInput(mishmesh::InputEvent::Select);    // confirm
  EXPECT_FALSE(panel.modalActive());
  EXPECT_EQ(4, svc.getAutoAdd().maxHops);
}

TEST(ContactsSettingsPanel, RemoveAllConfirmCallsService) {
  FakeContactsService svc;
  svc.cfg.overwriteOldest = true;     // hide "Notify when full" to keep nav indices stable
  mishmesh::AppletContext ctx; ctx.contacts = &svc;
  mishmesh::ContactsSettingsPanel panel;
  panel.begin(ctx);

  // Rows (autoAddAll on): AutoAddAll(0),Overwrite(1),MaxHops(2),
  //   RemoveNonUsers(3),RemoveNonFavourites(4),RemoveAll(5).
  for (int i = 0; i < 5; i++) panel.onInput(mishmesh::InputEvent::NavDown);
  panel.onInput(mishmesh::InputEvent::Select);    // opens confirm (defaults to Confirm)
  EXPECT_TRUE(panel.modalActive());
  panel.onInput(mishmesh::InputEvent::Select);    // confirm
  EXPECT_FALSE(panel.modalActive());
  bool called = false;
  for (auto& s : svc.calls) if (s == "removeall") called = true;
  EXPECT_TRUE(called);
}

#include <mishmesh/applets/SettingsDetailApplet.h>

TEST(SettingsDetailApplet, BindsBeginsAndRoutesInputToPanel) {
  StubPanel stub;
  mishmesh::SettingsDetailApplet detail;
  detail.setPanel(&stub);
  mishmesh::AppletContext ctx;
  detail.onStart(ctx);
  EXPECT_EQ(1, stub.begins);                       // begin() forwarded to the panel

  EXPECT_TRUE(detail.onInput(mishmesh::InputEvent::Select));
  EXPECT_EQ(1, stub.inputs);                       // input forwarded

  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  detail.onRender(c);
  EXPECT_GT(d.fills.size(), 0u);                   // header + body drew something
}

TEST(SettingsDetailApplet, BackBubblesWhenPanelDeclines) {
  class DeclineStub : public StubPanel {
  public:
    bool onInput(mishmesh::InputEvent) override { return false; }   // consume nothing
  } stub;
  mishmesh::SettingsDetailApplet detail;
  detail.setPanel(&stub);
  mishmesh::AppletContext ctx; detail.onStart(ctx);
  EXPECT_FALSE(detail.onInput(mishmesh::InputEvent::Back));   // bubbles -> host pops
}

#include <mishmesh/applets/SettingsApplet.h>
#include <mishmesh/core/AppletHost.h>

TEST(SettingsApplet, SelectPushesDetailWithChosenPanel) {
  FakeDisplayDriver d;
  mishmesh::AppletContext ctx;             // host fills app/contacts/messages as needed
  mishmesh::AppletHost host(&d, ctx);

  mishmesh::SettingsApplet menu;
  host.setRoot(&menu);
  EXPECT_EQ(10, menu.entryCountForTest());  // Home, Display, Battery, Contacts, Messages, Advert, Radio, Time, Experimental, System Info

  // Row 0 = Home: Select pushes the detail bound to homeSettings().
  host.dispatch(mishmesh::InputEvent::Select);
  EXPECT_EQ(&mishmesh::settingsDetailApplet(), host.foreground());

  host.dispatch(mishmesh::InputEvent::Back);   // pop back to the menu
  EXPECT_EQ(&menu, host.foreground());

  // Row 1 = Display.
  host.dispatch(mishmesh::InputEvent::NavDown);
  host.dispatch(mishmesh::InputEvent::Select);
  EXPECT_EQ(&mishmesh::settingsDetailApplet(), host.foreground());
}

TEST(SettingsApplet, RendersStatusBarHeader) {
  FakeDisplayDriver d;
  mishmesh::AppletContext ctx;
  mishmesh::AppletHost host(&d, ctx);
  mishmesh::SettingsApplet menu;
  host.setRoot(&menu);
  mishmesh::Canvas c(&d);
  menu.onRender(c);
  EXPECT_GT(d.fills.size(), 0u);                 // header + list drew something
  EXPECT_EQ(10, menu.entryCountForTest());       // Home/Display/Battery/Contacts/Messages/Advert/Radio/Time/Experimental/SystemInfo all available
}

#include <mishmesh/applets/settings/SystemInfoPanel.h>

namespace {
class FakeStatsApp : public mishmesh::AppServices {
public:
  mishmesh::SystemStats stats; bool ok = true;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  bool systemStats(mishmesh::SystemStats& out) const override {
    if (!ok) return false; out = stats; return true;
  }
};
}  // namespace

TEST(SystemInfoPanel, BuildsLinesFromServiceAndScrolls) {
  FakeStatsApp app; app.stats.heapFreeBytes = 145720; app.stats.contactsUsed = 12; app.stats.contactsMax = 100;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::SystemInfoPanel panel; panel.begin(ctx);
  EXPECT_STREQ("System Info", panel.title());
  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  panel.renderBody(c, 0, 0, 128, 50);            // first render builds lines
  EXPECT_GT(d.fills.size(), 0u);
  EXPECT_TRUE(panel.onInput(mishmesh::InputEvent::NavDown));   // ScrollText consumes scroll
  EXPECT_FALSE(panel.onInput(mishmesh::InputEvent::Back));     // Back bubbles
}

TEST(SystemInfoPanel, UnavailableServiceRendersSafely) {
  FakeStatsApp app; app.ok = false;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::SystemInfoPanel panel; panel.begin(ctx);
  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  panel.renderBody(c, 0, 0, 128, 50);            // must not crash; shows "Stats unavailable"
  SUCCEED();
}

#include <mishmesh/sound/Sounds.h>

namespace {
class FakeApp : public mishmesh::AppServices {
public:
  uint8_t ch = 0, dm = 0;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  uint8_t notifyTone(bool channel) const override { return channel ? ch : dm; }
  void setNotifyTone(bool channel, uint8_t encoded) override {
    if (channel) ch = encoded; else dm = encoded;
  }
};
}  // namespace

TEST(MessagesSettingsPanel, ShowsPerTypeSoundRows) {
  // app reports channel default = Silent, DM default = tone index 1 (Droplet)
  FakeApp app; app.ch = mishmesh::sound::NOTIFY_TONE_SILENT;
  app.dm = mishmesh::sound::NOTIFY_TONE_BASE + 1;
  FakeMessagesService svc;
  mishmesh::AppletContext ctx; ctx.app = &app; ctx.messages = &svc;
  mishmesh::MessagesSettingsPanel panel;
  panel.begin(ctx);
  // The two sound rows show the resolved tone names.
  using Row = mishmesh::MessagesSettingsPanel::Model;
  EXPECT_STREQ("Silent", panel.rowValueForTest(Row::ChannelSound));
  EXPECT_STREQ("Droplet", panel.rowValueForTest(Row::DirectSound));
}

TEST(SettingsApplet, ListsAllSections) {
  FakeDisplayDriver d;
  mishmesh::AppletContext ctx;
  mishmesh::AppletHost host(&d, ctx);
  mishmesh::SettingsApplet menu; host.setRoot(&menu);
  // Home/Display/Battery/Contacts/Messages/Advert/Radio/Time/Experimental/System Info.
  // Bluetooth moved to the home-screen quick toggle, so it is not a section.
  EXPECT_EQ(10, menu.entryCountForTest());
}

TEST(SettingsPanelLifecycle, DetailAppletCallsOnHideOnStop) {
  struct HidePanel : mishmesh::SettingsPanel {
    int hides = 0;
    const char* title() const override { return "Hide"; }
    void begin(mishmesh::AppletContext&) override {}
    int  renderBody(mishmesh::Canvas&, int, int, int, int) override { return 0; }
    bool onInput(mishmesh::InputEvent) override { return false; }
    void onHide() override { hides++; }
  } panel;

  mishmesh::settingsDetailApplet().setPanel(&panel);
  mishmesh::AppletContext ctx;
  mishmesh::settingsDetailApplet().onStart(ctx);
  EXPECT_EQ(panel.hides, 0);
  mishmesh::settingsDetailApplet().onStop();
  EXPECT_EQ(panel.hides, 1);
}

#include <mishmesh/applets/PathHashApplet.h>

namespace {
class FakePathHashApp : public mishmesh::AppServices {
public:
  uint8_t mode = 0;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 4000; }
  uint32_t epochSeconds() const override { return 0; }
  uint8_t pathHashMode() const override { return mode; }
  void setPathHashMode(uint8_t m) override { mode = m; }
};
}  // namespace

TEST(PathHashApplet, SelectWritesModeAndRadioReflects) {
  FakePathHashApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::PathHashApplet applet;
  applet.onStart(ctx);

  EXPECT_STREQ("Path hash size", applet.name());
  EXPECT_EQ(3, applet.count());
  EXPECT_STREQ("1 byte", applet.label(0));
  EXPECT_STREQ("2 byte", applet.label(1));
  EXPECT_STREQ("3 byte", applet.label(2));
  EXPECT_TRUE(applet.radioOn(0));            // starts at mode 0

  applet.onInput(mishmesh::InputEvent::NavDown);   // -> row 1
  applet.onInput(mishmesh::InputEvent::NavDown);   // -> row 2
  EXPECT_TRUE(applet.onInput(mishmesh::InputEvent::Select));
  EXPECT_EQ(2, app.mode);
  EXPECT_TRUE(applet.radioOn(2));
  EXPECT_FALSE(applet.radioOn(0));

  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  applet.onRender(c);                        // header + list draw, no crash
  EXPECT_GT(d.fills.size(), 0u);
}

#include <mishmesh/applets/settings/ExperimentalSettingsPanel.h>

TEST(ExperimentalSettingsPanel, ShowsPathHashSizeValue) {
  FakePathHashApp app; app.mode = 1;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::ExperimentalSettingsPanel panel;
  panel.begin(ctx);
  EXPECT_STREQ("Experimental", panel.title());
  EXPECT_STREQ("2 byte", panel.rowValueForTest(0));
}

TEST(ExperimentalSettingsPanel, SingletonIsStable) {
  EXPECT_EQ(&mishmesh::experimentalSettings(), &mishmesh::experimentalSettings());
}

namespace {
struct FakeBattApp : mishmesh::AppServices {
  int cal = 100, previewed = 100, saved = 100;
  const char* nodeName() const override { return "n"; }
  uint16_t batteryMillivolts() const override { return 3800; }
  uint16_t batteryMillivoltsLive() const override { return 3800; }
  uint32_t epochSeconds() const override { return 0; }
  int  batteryCalPercent() const override { return cal; }
  void previewBatteryCalibration(int p) override { previewed = p; }
  void setBatteryCalibration(int p) override { saved = p; cal = p; }
};
}

TEST(BatterySettingsPanel, DisplayStepperSetsMode) {
  mishmesh::uiPrefs().resetForTest();
  mishmesh::uiPrefs().begin(nullptr);
  FakeBattApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::BatterySettingsPanel& p = mishmesh::batterySettings();
  p.begin(ctx);
  EXPECT_STREQ("Battery", p.title());
  // Row 0 = Display: Select opens a modal stepper seeded at the current mode (Gauge).
  EXPECT_EQ(mishmesh::UiPrefs::BattMode::Gauge, mishmesh::uiPrefs().battMode());
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Select));
  EXPECT_TRUE(p.modalActive());
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::NavRight));   // Gauge -> Percent
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::NavRight));   // Percent -> Voltage
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Select));     // confirm
  EXPECT_FALSE(p.modalActive());
  EXPECT_EQ(mishmesh::UiPrefs::BattMode::Voltage, mishmesh::uiPrefs().battMode());
  // Cancel leaves the mode unchanged.
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Select));     // reopen, seeded at Voltage
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::NavLeft));    // stage Percent
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Cancel));     // bail
  EXPECT_FALSE(p.modalActive());
  EXPECT_EQ(mishmesh::UiPrefs::BattMode::Voltage, mishmesh::uiPrefs().battMode());
}

TEST(BatterySettingsPanel, CalibrationStepperPreviewsAndConfirms) {
  mishmesh::uiPrefs().resetForTest();
  mishmesh::uiPrefs().begin(nullptr);
  FakeBattApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::BatterySettingsPanel& p = mishmesh::batterySettings();
  p.begin(ctx);
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::NavDown));   // -> row 1 (Calibration)
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Select));    // open stepper at 100
  EXPECT_TRUE(p.modalActive());
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::NavRight));  // 100 -> 101, previews live
  EXPECT_EQ(101, app.previewed);
  EXPECT_EQ(100, app.saved);                                // not persisted yet
  EXPECT_TRUE(p.onInput(mishmesh::InputEvent::Select));    // confirm
  EXPECT_FALSE(p.modalActive());
  EXPECT_EQ(101, app.saved);
}

TEST(SettingsApplet, ExperimentalSectionPushesPanel) {
  FakeDisplayDriver d;
  mishmesh::AppletContext ctx;
  mishmesh::AppletHost host(&d, ctx);
  mishmesh::SettingsApplet menu;
  host.setRoot(&menu);
  EXPECT_EQ(10, menu.entryCountForTest());

  // Experimental is index 8 (Home,Display,Battery,Contacts,Messages,Advert,Radio,Time).
  for (int i = 0; i < 8; i++) host.dispatch(mishmesh::InputEvent::NavDown);
  host.dispatch(mishmesh::InputEvent::Select);
  EXPECT_EQ(&mishmesh::settingsDetailApplet(), host.foreground());
}

TEST(SettingsApplet, BatterySectionPushesPanel) {
  FakeDisplayDriver d;
  mishmesh::AppletContext ctx;
  mishmesh::AppletHost host(&d, ctx);
  mishmesh::SettingsApplet menu;
  host.setRoot(&menu);
  host.dispatch(mishmesh::InputEvent::NavDown);   // Home -> Battery (index 1)
  host.dispatch(mishmesh::InputEvent::Select);
  EXPECT_EQ(&mishmesh::settingsDetailApplet(), host.foreground());
}

namespace {
struct FakeKeyboard : mishmesh::BtKeyboard {
  mishmesh::BtKeyboardState st = mishmesh::BtKeyboardState::Unpaired;
  const char* nm = "";
  int forgets = 0;
  mishmesh::BtKeyboardState state() const override { return st; }
  const char* name() const override { return nm; }
  std::vector<const char*> found;
  int paired = -1;
  void startSearch() override { st = mishmesh::BtKeyboardState::Searching; }
  void stopSearch() override { st = mishmesh::BtKeyboardState::Unpaired; }
  int foundCount() const override { return (int)found.size(); }
  const char* foundName(int i) const override { return found[i]; }
  void pair(int i) override { paired = i; st = mishmesh::BtKeyboardState::Pairing; }
  void forget() override { forgets++; st = mishmesh::BtKeyboardState::Unpaired; nm = ""; }
};
struct KeyboardApp : FakeApp {
  FakeKeyboard kb;
  mishmesh::BtKeyboard* btKeyboard() override { return &kb; }
  uint32_t blePin() const override { return 4321; }
};
}

TEST(KeyboardSettings, PairsThePickedKeyboardAndForgetsAfterAsking) {
  KeyboardApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::KeyboardSettingsPanel panel;
  panel.begin(ctx);
  const mishmesh::ListModel& m = panel.modelForTest();
  EXPECT_EQ(2, m.count());
  EXPECT_STREQ("Find keyboard", m.label(1));

  panel.onInput(mishmesh::InputEvent::Select);
  app.kb.found = { "Neighbour", "K380" };
  ASSERT_EQ(4, m.count());
  panel.onInput(mishmesh::InputEvent::Select);          // on the status row: picks nothing
  EXPECT_EQ(-1, app.kb.paired);
  panel.onInput(mishmesh::InputEvent::NavDown);
  panel.onInput(mishmesh::InputEvent::NavDown);
  app.kb.found.push_back("Late");
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_EQ(1, app.kb.paired);
  ASSERT_EQ(3, m.count());
  EXPECT_STREQ("004321", m.value(1));

  app.kb.st = mishmesh::BtKeyboardState::Connected;
  app.kb.nm = "K380";
  FakeDisplayDriver d; mishmesh::Canvas c(&d);
  panel.renderBody(c, 0, 0, 128, 50);
  EXPECT_STREQ("K380", m.label(0));
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_TRUE(panel.modalActive());
  panel.onInput(mishmesh::InputEvent::Select);          // opens on Cancel
  EXPECT_EQ(0, app.kb.forgets);
  panel.onInput(mishmesh::InputEvent::Select);
  panel.onInput(mishmesh::InputEvent::NavRight);
  panel.onInput(mishmesh::InputEvent::Select);
  EXPECT_EQ(1, app.kb.forgets);
}

TEST(KeyboardSettings, LeavingStopsTheSearch) {
  KeyboardApp app;
  mishmesh::AppletContext ctx; ctx.app = &app;
  mishmesh::KeyboardSettingsPanel panel;
  panel.begin(ctx);
  panel.onInput(mishmesh::InputEvent::Select);
  panel.onHide();
  EXPECT_EQ(mishmesh::BtKeyboardState::Unpaired, app.kb.st);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
