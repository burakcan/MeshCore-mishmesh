#include <gtest/gtest.h>
#include <mishmesh/core/TouchGesture.h>
#include <mishmesh/core/GatedSource.h>
#include <mishmesh/core/PullMath.h>
#include <vector>

using namespace mishmesh;

namespace {
// The rig plays a finger through the injected reader and clock, then drains the
// source the way AppletHost does: poll() until it returns false, once per loop.
uint32_t g_now = 0;
uint32_t rigClock() { return g_now; }

struct Rig {
  bool touched = false;
  int x = 0, y = 0;
  TouchGestureSource src;
  std::vector<InputEvent> got;
  static bool read(void* ctx, int& ox, int& oy) {
    Rig* r = (Rig*)ctx; ox = r->x; oy = r->y; return r->touched;
  }
  explicit Rig(TouchTransform t = TouchTransform()) : src(read, this, rigClock, t) {}
  void loop(uint32_t t) {
    g_now = t;
    InputReport rep;
    while (src.poll(rep)) got.push_back(rep.event);
  }
  void down(int nx, int ny, uint32_t t) { touched = true; x = nx; y = ny; loop(t); }
  void move(int nx, int ny, uint32_t t) { down(nx, ny, t); }
  void up(uint32_t t) { touched = false; loop(t); }
};

typedef std::vector<InputEvent> Events;
}  // namespace

TEST(TouchGesture, TapEmitsSelect) {
  Rig r;
  r.down(50, 50, 0);
  r.up(100);
  EXPECT_EQ(Events({InputEvent::Select}), r.got);
}

TEST(TouchGesture, TapWithJitterStillSelect) {
  Rig r;
  r.down(50, 50, 0);
  r.move(54, 53, 40);
  r.up(120);
  EXPECT_EQ(Events({InputEvent::Select}), r.got);
}

TEST(TouchGesture, LongPressFiresOnceNoTap) {
  Rig r;
  r.down(50, 50, 0);
  r.move(51, 50, 650);
  EXPECT_EQ(Events({InputEvent::SelectLong}), r.got);
  r.move(51, 51, 800);
  r.up(900);
  EXPECT_EQ(Events({InputEvent::SelectLong}), r.got);
}

TEST(TouchGesture, SwipeUpIsNavDown) {
  Rig r;
  r.down(80, 90, 0); r.move(80, 75, 60); r.move(80, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavDown}), r.got);
}

TEST(TouchGesture, SwipeDownIsNavUp) {
  Rig r;
  r.down(80, 30, 0); r.move(80, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavUp}), r.got);
}

TEST(TouchGesture, SwipeLeftIsNavRight) {
  Rig r;
  r.down(100, 60, 0); r.move(70, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavRight}), r.got);
}

TEST(TouchGesture, SwipeRightIsNavLeft) {
  Rig r;
  r.down(40, 60, 0); r.move(70, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavLeft}), r.got);
}

TEST(TouchGesture, ShortDragIsNothing) {
  Rig r;
  r.down(50, 50, 0); r.move(59, 50, 100); r.up(150);
  EXPECT_TRUE(r.got.empty());
}

TEST(TouchGesture, SlowShortDragPastLongPressIsNothing) {
  // Travel beyond the tap slop disqualifies the long press even if held long.
  Rig r;
  r.down(50, 50, 0); r.move(58, 50, 300); r.move(59, 50, 900); r.up(1000);
  EXPECT_TRUE(r.got.empty());
}

TEST(TouchGesture, DominantAxisWins) {
  Rig r;
  r.down(80, 60, 0); r.move(110, 46, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavLeft}), r.got);
}

TEST(TouchGesture, SuspendedDropsContact) {
  Rig r;
  r.src.setSuspended(true);
  r.down(50, 50, 0); r.up(100);
  r.down(50, 50, 200); r.move(50, 20, 300); r.up(350);
  EXPECT_TRUE(r.got.empty());
}

TEST(TouchGesture, ContactAcrossWakeIgnored) {
  Rig r;
  r.src.setSuspended(true);
  r.down(80, 90, 0);
  r.src.setSuspended(false);
  r.move(80, 60, 100);
  r.up(150);
  EXPECT_TRUE(r.got.empty());
  r.down(50, 50, 300); r.up(380);
  EXPECT_EQ(Events({InputEvent::Select}), r.got);
}

TEST(TouchGesture, SuspendMidContactCancelsIt) {
  Rig r;
  r.down(50, 50, 0);
  r.src.setSuspended(true);
  r.src.setSuspended(false);
  r.up(100);
  EXPECT_TRUE(r.got.empty());
}

TEST(TouchGesture, BackToBackGestures) {
  Rig r;
  r.down(50, 50, 0); r.up(80);
  r.down(80, 90, 200); r.move(80, 60, 300); r.up(320);
  EXPECT_EQ(Events({InputEvent::Select, InputEvent::NavDown}), r.got);
}

TEST(TouchGesture, TransformSwapXY) {
  TouchTransform t; t.swapXY = true;
  Rig r(t);
  // Raw finger travel is -x; swapped, it reads as the finger moving up.
  r.down(100, 60, 0); r.move(70, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavDown}), r.got);
}

TEST(TouchGesture, MirrorYFlipsVertical) {
  TouchTransform t; t.mirrorY = true;
  Rig r(t);
  r.down(80, 90, 0); r.move(80, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavUp}), r.got);
}

TEST(TouchGesture, MirrorXFlipsHorizontal) {
  TouchTransform t; t.mirrorX = true;
  Rig r(t);
  r.down(100, 60, 0); r.move(70, 60, 120); r.up(150);
  EXPECT_EQ(Events({InputEvent::NavLeft}), r.got);
}

TEST(TouchGesture, OneSamplePerLoop) {
  // A drain must end after one sample; otherwise the host's poll-until-false
  // loop would spin on a held finger forever.
  Rig r;
  r.touched = true; r.x = 50; r.y = 50;
  g_now = 0;
  InputReport rep;
  EXPECT_FALSE(r.src.poll(rep));
  EXPECT_FALSE(r.src.poll(rep));
  r.touched = false;
  g_now = 80;
  ASSERT_TRUE(r.src.poll(rep));
  EXPECT_EQ(InputEvent::Select, rep.event);
  EXPECT_FALSE(r.src.poll(rep));
}

TEST(TouchGesture, FeedClassifiesWithoutReader) {
  Rig r;
  r.src.feed(true, 50, 50, 0);
  r.src.feed(false, 0, 0, 90);
  g_now = 90;
  InputReport rep;
  ASSERT_TRUE(r.src.poll(rep));   // the pending tap drains before any sample
  EXPECT_EQ(InputEvent::Select, rep.event);
}

namespace {
bool g_gateOpen = true;
bool gate(void*) { return g_gateOpen; }

int g_reads = 0;
bool countingRead(void*, int& x, int& y) { g_reads++; x = 0; y = 0; return false; }

struct OneShot : InputSource {
  bool fired = false;
  bool poll(InputReport& out) override {
    if (fired) return false;
    fired = true; out.event = InputEvent::Back; return true;
  }
};
}  // namespace

// The gate is checked inside poll(), so a panel that goes dark mid-loop (auto
// off inside AppletHost::loop) suspends the source on its very next sample.
TEST(TouchGesture, GateClosingMidContactCancelsIt) {
  Rig r;
  g_gateOpen = true;
  r.src.setGate(gate, nullptr);
  r.down(50, 50, 0);
  g_gateOpen = false;
  r.up(80);
  EXPECT_TRUE(r.got.empty());
  g_gateOpen = true;
  r.up(150);                         // panel back on, finger already off
  r.down(50, 50, 200); r.up(260);
  EXPECT_EQ(Events({InputEvent::Select}), r.got);
}

TEST(TouchGesture, NoPanelReadsWhileSuspended) {
  g_reads = 0;
  TouchGestureSource s(countingRead, nullptr, rigClock);
  s.setSuspended(true);
  InputReport rep;
  for (int i = 0; i < 5; i++) { g_now = i * 100; s.poll(rep); }
  EXPECT_EQ(0, g_reads);
}

TEST(TouchGesture, SamplesAreRateLimited) {
  g_reads = 0;
  TouchGestureSource s(countingRead, nullptr, rigClock);
  InputReport rep;
  g_now = 1000;
  s.poll(rep); s.poll(rep); s.poll(rep); s.poll(rep);
  EXPECT_EQ(1, g_reads);
  g_now = 1000 + TouchGestureSource::MIN_SAMPLE_MS;
  s.poll(rep); s.poll(rep);
  EXPECT_EQ(2, g_reads);
}

TEST(TouchGesture, FingerHeldThroughSuspensionStillIgnored) {
  // No samples are taken while suspended, so the source cannot see the finger
  // land; it must still refuse a contact already in progress at resume.
  Rig r;
  r.src.setSuspended(true);
  r.touched = true; r.x = 80; r.y = 90; r.loop(0);
  r.src.setSuspended(false);
  r.move(80, 60, 100);
  r.up(150);
  EXPECT_TRUE(r.got.empty());
}

TEST(GatedSource, DropsEventsWhileClosed) {
  OneShot inner;
  g_gateOpen = false;
  GatedSource g(&inner, gate, nullptr);
  InputReport rep;
  EXPECT_FALSE(g.poll(rep));
  EXPECT_TRUE(inner.fired);          // still drained, so nothing replays later
  g_gateOpen = true;
  EXPECT_FALSE(g.poll(rep));
}

TEST(GatedSource, PassesEventsWhileOpen) {
  OneShot inner;
  g_gateOpen = true;
  GatedSource g(&inner, gate, nullptr);
  InputReport rep;
  ASSERT_TRUE(g.poll(rep));
  EXPECT_EQ(InputEvent::Back, rep.event);
}

// At native resolution a finger's wobble covers twice the pixels, so the
// adapter doubles the thresholds rather than the source assuming a zoom.
TEST(TouchGesture, ThresholdsAreConfigurable) {
  g_now = 0;
  static bool tch; static int tx, ty;
  TouchGestureSource s(
      [](void*, int& x, int& y) { x = tx; y = ty; return tch; }, nullptr, rigClock,
      TouchTransform(), 12, 24);
  InputReport rep;
  std::vector<InputEvent> got;
  auto loop = [&](uint32_t t) { g_now = t; while (s.poll(rep)) got.push_back(rep.event); };
  tch = true; tx = 100; ty = 100; loop(0);
  tx = 110; loop(50);                 // 10 px: still a tap at slop 12
  tch = false; loop(100);
  EXPECT_EQ(Events({InputEvent::Select}), got);
  got.clear();
  tch = true; tx = 100; ty = 100; loop(1000);
  ty = 80; loop(1050);                // 20 px: under the 24 px swipe threshold
  tch = false; loop(1100);
  EXPECT_TRUE(got.empty());
}

// Pull sheets: the decisions behind drag-to-open, kept free of LVGL.
TEST(PullMath, BottomOpensOnlyOnUpwardDrag) {
  EXPECT_FALSE(pull::startsPull(pull::Edge::Bottom, false, 20));
  EXPECT_FALSE(pull::startsPull(pull::Edge::Bottom, false, -8));
  EXPECT_TRUE(pull::startsPull(pull::Edge::Bottom, false, -9));
  EXPECT_TRUE(pull::startsPull(pull::Edge::Bottom, true, 9));
}

TEST(PullMath, TopOpensOnlyOnDownwardDrag) {
  EXPECT_TRUE(pull::startsPull(pull::Edge::Top, false, 9));
  EXPECT_FALSE(pull::startsPull(pull::Edge::Top, false, -20));
}

TEST(PullMath, SmallWobbleIsStillATap) {
  for (int32_t dy = -8; dy <= 8; dy++) {
    EXPECT_FALSE(pull::startsPull(pull::Edge::Top, false, dy));
    EXPECT_FALSE(pull::startsPull(pull::Edge::Bottom, false, dy));
  }
}

TEST(PullMath, FollowClamps) {
  EXPECT_EQ(50, pull::follow(pull::Edge::Bottom, 0, -50, 200));
  EXPECT_EQ(200, pull::follow(pull::Edge::Bottom, 150, -100, 200));
  EXPECT_EQ(0, pull::follow(pull::Edge::Bottom, 20, 100, 200));
  EXPECT_EQ(30, pull::follow(pull::Edge::Top, 0, 30, 200));
}

TEST(PullMath, SettlesByFlickThenHalfWay) {
  EXPECT_TRUE(pull::settlesOpen(pull::Edge::Bottom, 10, 200, -9));
  EXPECT_FALSE(pull::settlesOpen(pull::Edge::Bottom, 190, 200, 9));
  EXPECT_TRUE(pull::settlesOpen(pull::Edge::Bottom, 101, 200, 0));
  EXPECT_FALSE(pull::settlesOpen(pull::Edge::Bottom, 100, 200, 0));
  EXPECT_TRUE(pull::settlesOpen(pull::Edge::Top, 10, 200, 9));
}

TEST(PullMath, ScrimScales) {
  EXPECT_EQ(0, pull::scrimOpa(0, 200, 153));
  EXPECT_EQ(153, pull::scrimOpa(200, 200, 153));
  EXPECT_EQ(76, pull::scrimOpa(100, 200, 153));
  EXPECT_EQ(0, pull::scrimOpa(50, 0, 153));
}

TEST(PullMath, SecondSheetCannotStartWhileOneOwnsThePress) {
  pull::PressOwner o;
  int a, b;
  EXPECT_TRUE(o.claim(&a));
  EXPECT_FALSE(o.claim(&b));
  o.release(&b);
  EXPECT_FALSE(o.claim(&b));
  o.release(&a);
  EXPECT_TRUE(o.claim(&b));
}

TEST(PullMath, NewPressClearsTheOwner) {
  pull::PressOwner o;
  int a, b;
  EXPECT_TRUE(o.claim(&a));
  o.clear();
  EXPECT_TRUE(o.claim(&b));
  EXPECT_FALSE(o.claim(&a));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
