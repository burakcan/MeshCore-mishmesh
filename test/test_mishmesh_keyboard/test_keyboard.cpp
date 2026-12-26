#include <gtest/gtest.h>
#include <deque>
#include <string>
#include <vector>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/HidKeyboardSource.h>
#include <mishmesh/core/PadKeyDecoder.h>
#include "FakeDisplayDriver.h"
using namespace mishmesh;

namespace {
uint32_t g_now = 0;
uint32_t fakeClock() { return g_now; }

struct Kb : HidKeyboardSource {
  Kb() : HidKeyboardSource(fakeClock) { g_now = 1000; }
  void keys(uint8_t mods, std::vector<uint8_t> k) {
    uint8_t r[8] = { mods, 0 };
    for (size_t i = 0; i < k.size(); i++) r[2 + i] = k[i];
    onReport(r, 8);
  }
  std::string typed() {
    std::string s;
    InputReport r;
    while (poll(r)) if (r.ch) s += r.ch;
    return s;
  }
};

struct QueueSource : InputSource {
  std::deque<InputReport> q;
  bool poll(InputReport& out) override {
    if (q.empty()) return false;
    out = q.front(); q.pop_front();
    return true;
  }
};

struct Screen : Applet {
  bool takesText = false;
  std::string text, pads;
  std::vector<InputEvent> events;
  Screen() : Applet("s") {}
  int onRender(Canvas&) override { return 1000; }
  bool onInput(InputEvent e) override { events.push_back(e); return true; }
  bool onTextInput(char c) override { if (takesText) text += c; return takesText; }
  bool onPadKey(char c, bool held) override { if (takesText) pads += held ? '!' : c; return takesText; }
};
}

TEST(HidKeyboard, TypesEachKeyOnceWhileOthersStayDown) {
  Kb kb;
  kb.keys(0, {0x0B});                 // h
  kb.keys(0, {0x0B, 0x0C});           // h still down, i pressed
  kb.keys(0, {0x0C});
  kb.keys(0, {});
  kb.keys(0x02, {0x1E});              // shift + 1
  kb.keys(0, {});
  kb.keys(0x20, {0x04});              // right shift + a
  EXPECT_EQ("hi!A", kb.typed());
}

TEST(HidKeyboard, SymbolTableEnds) {
  Kb kb;
  kb.keys(0, {0x27}); kb.keys(0, {0x2C}); kb.keys(0, {0x2D}); kb.keys(0, {0x38});
  kb.keys(0x02, {0x2D}); kb.keys(0x02, {0x38});
  kb.keys(0, {0x54}); kb.keys(0, {0x62}); kb.keys(0, {0x63});
  EXPECT_EQ("0 -/_?/0.", kb.typed());
  kb.keys(0, {0x2A}); kb.keys(0, {0x28});
  EXPECT_EQ("\b\n", kb.typed());
}

TEST(HidKeyboard, CapsLockTurnsLettersOnly) {
  Kb kb;
  kb.keys(0, {0x39}); kb.keys(0, {});
  kb.keys(0, {0x04}); kb.keys(0, {0x1E}); kb.keys(0x02, {0x05});
  EXPECT_EQ("A1b", kb.typed());
}

TEST(HidKeyboard, ShortcutsDoNotType) {
  Kb kb;
  kb.keys(0x01, {0x06}); kb.keys(0x08, {0x04});
  EXPECT_EQ("", kb.typed());
}

TEST(HidKeyboard, ArrowsEscapeAndEnterNavigate) {
  Kb kb;
  InputReport r;
  kb.keys(0, {0x52});
  ASSERT_TRUE(kb.poll(r)); EXPECT_EQ(InputEvent::NavUp, r.event); EXPECT_EQ(0, r.ch);
  EXPECT_EQ(maskBit(InputEvent::NavUp), kb.heldMask());
  kb.keys(0, {0x29});
  ASSERT_TRUE(kb.poll(r)); EXPECT_EQ(InputEvent::Back, r.event);
  kb.keys(0, {0x28});
  ASSERT_TRUE(kb.poll(r)); EXPECT_EQ(InputEvent::Select, r.event); EXPECT_EQ('\n', r.ch);
}

TEST(HidKeyboard, IgnoresOtherReportsAndRollover) {
  Kb kb;
  const uint8_t media[2] = { 0xE9, 0x00 };
  kb.onReport(media, 2);
  kb.keys(0, {1, 1, 1, 1, 1, 1});
  const uint8_t seven[7] = { 0, 0x04 };
  kb.onReport(seven, 7);
  EXPECT_EQ("a", kb.typed());
}

TEST(HidKeyboard, RepeatsCharactersAndWhatTheScreenAsksFor) {
  Kb kb;
  kb.setRepeatMask(maskBit(InputEvent::NavDown));
  InputReport r;
  kb.keys(0, {0x2A});
  ASSERT_TRUE(kb.poll(r)); EXPECT_FALSE(r.repeat);
  g_now += 449; EXPECT_FALSE(kb.poll(r));
  g_now += 1;   ASSERT_TRUE(kb.poll(r)); EXPECT_TRUE(r.repeat); EXPECT_EQ('\b', r.ch);
  EXPECT_FALSE(kb.poll(r));                    // once per interval: the host polls in a loop
  kb.keys(0, {});
  g_now += 1000; EXPECT_FALSE(kb.poll(r));

  kb.keys(0, {0x51}); ASSERT_TRUE(kb.poll(r));
  g_now += 500; EXPECT_TRUE(kb.poll(r));
  kb.keys(0, {0x28}); ASSERT_TRUE(kb.poll(r));  // Enter
  g_now += 5000; EXPECT_FALSE(kb.poll(r));
}

TEST(HidKeyboard, AHeldKeyDoesNotLeakIntoTheNextScreen) {
  Kb kb;
  InputReport r;
  kb.keys(0, {0x04}); ASSERT_TRUE(kb.poll(r));
  kb.setRepeatMask(0);
  g_now += 5000; EXPECT_FALSE(kb.poll(r));
}

TEST(HidKeyboard, LosingTheLinkOrAReportReleasesTheKeys) {
  Kb kb;
  InputReport r;
  kb.keys(0, {0x04}); ASSERT_TRUE(kb.poll(r));
  kb.onDisconnect();
  g_now += 5000; EXPECT_FALSE(kb.poll(r));

  for (int i = 0; i < 100; i++) kb.keys(0, {(uint8_t)(0x04 + i % 2)});   // overruns the queue
  EXPECT_EQ(64u, kb.typed().size());
  g_now += 5000; EXPECT_FALSE(kb.poll(r));
}

TEST(PadKeys, TapReportsOnReleaseHoldReportsOnce) {
  PadKeyDecoder d;
  InputReport r;
  EXPECT_FALSE(d.onKey('8', true, 100, r));
  ASSERT_TRUE(d.onKey('8', false, 200, r));
  EXPECT_EQ('8', r.ch); EXPECT_TRUE(r.pad); EXPECT_FALSE(r.held);
  EXPECT_EQ(InputEvent::NavDown, r.event);

  d.onKey('5', true, 1000, r);
  EXPECT_FALSE(d.tick(1000 + PadKeyDecoder::HOLD_MS - 1, r));
  ASSERT_TRUE(d.tick(1000 + PadKeyDecoder::HOLD_MS, r));
  EXPECT_TRUE(r.held); EXPECT_EQ(InputEvent::SelectLong, r.event);
  EXPECT_FALSE(d.tick(9000, r));
  EXPECT_FALSE(d.onKey('5', false, 9000, r));
}

TEST(PadKeys, ASecondPressReplacesTheFirst) {
  PadKeyDecoder d;
  InputReport r;
  d.onKey('1', true, 0, r); d.onKey('2', true, 50, r);
  EXPECT_FALSE(d.onKey('1', false, 60, r));
  ASSERT_TRUE(d.onKey('2', false, 70, r));
  EXPECT_EQ('2', r.ch);
}

TEST(KeyboardRouting, TextWinsAndTheEventIsTheFallback) {
  FakeDisplayDriver d;
  AppletHost host(&d, AppletContext());
  Screen s;
  QueueSource src;
  host.setRoot(&s);
  host.addSource(&src);

  InputReport enter; enter.ch = '\n'; enter.event = InputEvent::Select;
  InputReport two; two.ch = '2'; two.pad = true; two.event = InputEvent::NavUp;

  src.q = { enter, two };
  host.loop(10);
  EXPECT_EQ((std::vector<InputEvent>{ InputEvent::Select, InputEvent::NavUp }), s.events);

  s.events.clear(); s.takesText = true;
  two.held = true;
  src.q = { enter, two };
  host.loop(20);
  EXPECT_TRUE(s.events.empty());
  EXPECT_EQ("\n", s.text);
  EXPECT_EQ("!", s.pads);
}

TEST(KeyboardRouting, TypingThroughASlowRefreshLosesNothing) {
  struct SlowPanel : FakeDisplayDriver {
    void (*fn)(const void*) = nullptr;
    const void* arg = nullptr;
    void setBusyPoll(void (*f)(const void*), const void* a) override { fn = f; arg = a; }
  } d;
  AppletHost host(&d, AppletContext());
  Screen s;
  s.takesText = true;
  QueueSource src;
  host.setRoot(&s);
  host.addSource(&src);
  const std::string typed = "the quick brown fox";
  for (char c : typed) { InputReport r; r.ch = c; src.q.push_back(r); }
  ASSERT_NE(nullptr, d.fn);
  d.fn(d.arg); d.fn(d.arg);
  host.loop(10);
  EXPECT_EQ(typed, s.text);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
