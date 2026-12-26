#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Anim.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/InputSource.h>
#include <mishmesh/core/SleepScreen.h>
#include <mishmesh/core/WakeHome.h>
#include <mishmesh/text/Fonts.h>
#include <helpers/ui/DisplayDriver.h>
#include <string.h>
#include <stdio.h>
#ifdef MISHMESH_INPUT_PROFILE
#include <Arduino.h>   // millis() for sub-render frame timing
#endif

namespace mishmesh {

static const uint32_t TOAST_MS = 1400;

// Top-right new-message bubble: slides in, holds, slides back out.
static const uint32_t BUBBLE_MS      = 2200;
static const uint32_t BUBBLE_SLIDE_MS = 160;
static const uint32_t BUBBLE_TICK_MS  = 40;   // animation cadence while sliding

// Minimum spacing between timer-driven flushes on a panel where a flush costs
// hundreds of ms. Applets ask to be re-rendered every 250-1000ms as an idle
// re-poll, which on e-ink means refreshing back to back forever - so a press
// lands mid-flush instead of on an idle panel. Input-driven repaints (_dirty)
// are never held back, and a deferred render is only late, never skipped: the
// applet's own deadline stays in the past until it runs.
static const uint32_t EINK_MIN_FLUSH_GAP_MS = 1000;

AppletHost::AppletHost(DisplayDriver* display, const AppletContext& ctx)
    : _display(display), _canvas(display), _ctx(ctx),
      _depth(0), _nsources(0),
      _next_render_at(0), _last_flush_ms(0), _has_rendered(false), _dirty(true),
      _loop_now(0), _auto_off_ms(30000), _last_activity(0), _activity_init(false),
      _last_input_ms(0), _slept_at(0), _wake_home_ms(wakeHomeMillis(2)),
      _sleep_face(0), _sleep_orient(SLEEP_ORIENT_AUTO), _ui_rotation(0),
      _sleep_rotated(false), _sleep_requested(false),
      _sleep_next_at(0), _sleep_has_next(false),
      _sleep_full_at(SLEEP_FULL_REFRESH_MS), _sleep_paints(0),
      _toast_until(0), _toast_pending(false),
      _bubble_start(0), _bubble_until(0), _bubble_pending(false), _bubble_unread(0) {
  for (int i = 0; i < MAX_STACK; i++) _stack[i] = nullptr;
  for (int i = 0; i < MAX_SOURCES; i++) _sources[i] = nullptr;
  _toast_msg[0] = 0;
  _busy_count = 0;
  _ctx.host = this;
  _ctx.inputState = &_input_state;
  if (_display != nullptr) {
    setReducedMotion(_display->isEink());
    setLightBackgroundPanel(_display->hasLightBackground());
    _display->setBusyPoll(&AppletHost::busyPollThunk, this);
    // Sleep faces are painted after turnOff(); a driver that blanks the glass
    // and drops frames while off would lose them. No-op off e-ink.
    _display->setRetainImageWhenOff(true);
  }
}

void AppletHost::busyPollThunk(const void* self) {
  ((AppletHost*)(uintptr_t)self)->pollDuringBusy();
}

void AppletHost::pollDuringBusy() {
  for (int i = 0; i < _nsources; i++) {
    if (_sources[i] == nullptr) continue;
    // Once full, leave the rest with the source: a keyboard has its own queue.
    InputReport rep;
    while (_busy_count < BUSY_QUEUE && (rep = InputReport(), _sources[i]->poll(rep))) {
      _busyQueue[_busy_count++] = rep;
    }
  }
  if (_busy_hook) _busy_hook(_busy_hook_arg);
}

bool AppletHost::displaySupportsUiScale() const {
  return _display != nullptr && _display->supportsUiScale();
}

void AppletHost::applyUiScale(int mult) {
  if (_display == nullptr || !_display->supportsUiScale()) return;
  _display->setUiScale(mult);
  rebuildCanvas();
}

bool AppletHost::displaySupportsOrientation() const {
  return _display != nullptr && _display->supportsOrientation();
}

void AppletHost::setInputRotation(int quarters) {
  _input_user = ((quarters % 4) + 4) % 4;
  pushInputRotation();
}

void AppletHost::setInputMountRotation(int quarters) {
  _input_mount = ((quarters % 4) + 4) % 4;
  pushInputRotation();
}

void AppletHost::pushInputRotation() {
  const int total = inputRotation();
  for (int i = 0; i < _nsources; i++) {
    if (_sources[i] != nullptr) _sources[i]->setRotation(total);
  }
}

void AppletHost::applyDisplayRotation(int quarters) {
  if (_display == nullptr || !_display->supportsOrientation()) return;
  setUiRotation(quarters);
  _display->setDisplayRotation(quarters);
  rebuildCanvas();
}

// width()/height() have moved under us; anything cached against the old size is
// re-derived on the next frame.
void AppletHost::rebuildCanvas() {
  _canvas = Canvas(_display, _loop_now);
  _display->clear();            // the old layout is still on a bistable panel
  _dirty = true;
}

void AppletHost::postToast(const char* msg) {
  copyStr(_toast_msg, sizeof(_toast_msg), msg ? msg : "");
  _toast_pending = true;   // stamped with a deadline on the next loop (needs now)
  _dirty = true;
}

void AppletHost::postBubble(uint16_t unread) {
  _bubble_unread = unread;
  _bubble_pending = true;   // stamped with a deadline on the next loop (needs now)
  _dirty = true;
}

bool AppletHost::isDisplayOn() const {
  return _display != nullptr && _display->isOn();
}

void AppletHost::wakeDisplay() {
  restoreSleepRotation();
  if (_display != nullptr && !_display->isOn()) _display->turnOn();
  // Restart the auto-off window so the panel we just woke isn't blanked again on
  // the next loop: clearing _activity_init makes loop() restamp _last_activity to
  // the current now (same path used at first boot).
  _activity_init = false;
  _dirty = true;
}

void AppletHost::addSource(InputSource* src) {
  if (src == nullptr || _nsources >= MAX_SOURCES) return;
  src->setRotation(inputRotation());   // sources are added after the prefs are read
  Applet* fg = foreground();
  src->setRepeatMask(fg != nullptr ? fg->repeatMask() : 0);
  _sources[_nsources++] = src;
}

Applet* AppletHost::foreground() const {
  return _depth > 0 ? _stack[_depth - 1] : nullptr;
}

bool AppletHost::wakeResetsToHome(uint32_t now_ms) const {
  if (_wake_home_ms == WAKE_HOME_NEVER) return false;
  if (_slept_at == 0) return false;
  if (_wake_home_ms != 0 && now_ms - _slept_at <= _wake_home_ms) return false;
  for (int i = 0; i < _depth; i++) {
    if (_stack[i] != nullptr && _stack[i]->keepOnWake()) return false;
  }
  return true;
}

bool AppletHost::deviceLocked() const {
  Applet* fg = foreground();
  return fg != nullptr && fg->locksDevice();
}

void AppletHost::applyInputContext() {
  Applet* fg = foreground();
  const uint16_t mask = fg != nullptr ? fg->repeatMask() : 0;
  for (int i = 0; i < _nsources; i++) {
    if (_sources[i] != nullptr) _sources[i]->setRepeatMask(mask);
  }
}

void AppletHost::setRoot(Applet* root) {
  if (root == nullptr || _depth != 0) return;
  if (_display != nullptr && !_display->isOn()) _display->turnOn();  // panels boot off
  _stack[0] = root;
  _depth = 1;
  root->onStart(_ctx);
  root->onForeground();
  applyInputContext();
  _dirty = true;
}

void AppletHost::push(Applet* a) {
  if (a == nullptr || _depth >= MAX_STACK) return;
  Applet* cur = foreground();
  if (cur != nullptr) cur->onBackground();
  _stack[_depth++] = a;
  a->onStart(_ctx);
  a->onForeground();
  applyInputContext();
  _dirty = true;
}

void AppletHost::pop() {
  if (_depth <= 1) return;   // keep the root
  Applet* top = _stack[_depth - 1];
  top->onBackground();
  top->onStop();
  _stack[--_depth] = nullptr;
  Applet* revealed = foreground();
  if (revealed != nullptr) revealed->onForeground();
  applyInputContext();
  _dirty = true;
}

void AppletHost::popToRoot() {
  while (_depth > 1) pop();
}

void AppletHost::replace(Applet* a) {
  if (a == nullptr || _depth == 0) return;
  Applet* top = _stack[_depth - 1];
  top->onBackground();
  top->onStop();
  _stack[_depth - 1] = a;
  a->onStart(_ctx);
  a->onForeground();
  applyInputContext();
  _dirty = true;
}

void AppletHost::dispatch(InputEvent ev, bool repeat) {
  Applet* fg = foreground();
  if (fg == nullptr) return;
  bool consumed = fg->onInput(ev);
  // A long-press the screen doesn't use falls back to a normal press, so an
  // over-long center press still activates (e.g. opens the focused menu item)
  // instead of silently doing nothing. Screens that handle SelectLong consume it.
  if (!consumed && ev == InputEvent::SelectLong) consumed = fg->onInput(InputEvent::Select);
  // Auto-repeat (held button) must never pop: a hold that empties a text field
  // should stop there, not exit - and never cascade through screens. Only a
  // fresh, unconsumed Back pops.
  if (!consumed && ev == InputEvent::Back && !repeat) {
    pop();
  }
  _dirty = true;
}

// A user wake (not the passive notification path). After a long sleep, reset
// navigation to home unless something on the stack wants to stay put. Forced
// inline so the key-press path compiles as it did before userWake() shared it.
__attribute__((always_inline)) inline void AppletHost::wakeForUser(uint32_t now_ms) {
  restoreSleepRotation();
  if (wakeResetsToHome(now_ms)) popToRoot();
  _slept_at = 0;
  _display->turnOn();
  _dirty = true;
}

void AppletHost::userWake(uint32_t now_ms) {
  if (_display == nullptr || _display->isOn()) return;
  _last_activity = now_ms;
  _last_input_ms = now_ms;
  wakeForUser(now_ms);
}

static bool offerText(Applet* a, const InputReport& rep) {
  if (a == nullptr || rep.ch == 0) return false;
  return rep.pad ? a->onPadKey(rep.ch, rep.held) : a->onTextInput(rep.ch);
}

void AppletHost::handleReport(const InputReport& rep, uint32_t now_ms) {
  _last_activity = now_ms;
  _last_input_ms = now_ms;   // unconditional: a wake press still counts as input
#ifdef MISHMESH_INPUT_PROFILE
  if (!rep.repeat) _prof.recordPolled();   // a discrete press edge was sampled
#endif
  if (_display != nullptr && !_display->isOn()) {
    wakeForUser(now_ms);   // the press wakes; only an opt-in screen also receives it
    Applet* woken = foreground();   // popToRoot above may have changed it
    if (woken != nullptr && woken->wakePressCounts()) {
      // Deliberately not through dispatch(): its unconsumed-Back fallback pops the
      // screen, and a wake press must never navigate.
      if (!offerText(woken, rep) && rep.event != InputEvent::None) woken->onInput(rep.event);
    }
  } else {
#ifdef MISHMESH_INPUT_PROFILE
    if (!rep.repeat) _prof.recordDispatched();
#endif
    if (offerText(foreground(), rep)) _dirty = true;
    else if (rep.event != InputEvent::None) dispatch(rep.event, rep.repeat);
  }
}

void AppletHost::pumpInput(uint32_t now_ms) {
  uint8_t queued = _busy_count;
  _busy_count = 0;
  for (uint8_t i = 0; i < queued; i++) handleReport(_busyQueue[i], now_ms);
  for (int i = 0; i < _nsources; i++) {
    if (_sources[i] == nullptr) continue;
    InputReport rep;                       // fresh each poll: `repeat` defaults false
    while ((rep = InputReport(), _sources[i]->poll(rep))) {
      handleReport(rep, now_ms);
    }
  }
}

void AppletHost::refreshInputState() {
  uint16_t held = 0;
  for (int i = 0; i < _nsources; i++) {
    if (_sources[i] != nullptr) held |= _sources[i]->heldMask();
  }
  _input_state.held = held;
}

void AppletHost::loop(uint32_t now_ms) {
  _loop_now = now_ms;
  if (!_activity_init) {
    _last_activity = now_ms;
    _activity_init = true;
  }

#ifdef MISHMESH_INPUT_PROFILE
  _prof.tick(now_ms);
  // Repaint the overlay a few times a second even when the UI is otherwise idle,
  // so the live counters keep updating while you press.
  if (now_ms - _prof_last_paint >= 300) { _prof_last_paint = now_ms; _dirty = true; }
#endif

  pumpInput(now_ms);

  refreshInputState();   // [add] live held-button snapshot for real-time applets

  if (_toast_pending) {            // applet posted during input dispatch; stamp it now
    _toast_until = now_ms + TOAST_MS;
    _toast_pending = false;
    _dirty = true;
  }

  if (_bubble_pending) {           // posted from notify() (mesh callback); stamp it now
    _bubble_start = now_ms;
    _bubble_until = now_ms + BUBBLE_MS;
    _bubble_pending = false;
    _dirty = true;
  }

  if (_sleep_requested) {
    _sleep_requested = false;
    enterSleep(now_ms);   // an explicit ask outranks blocksSleep()
  } else if (_auto_off_ms > 0 && _display != nullptr && _display->isOn()) {
    Applet* fg = foreground();
    if (fg != nullptr && fg->blocksSleep()) {
      // Hold the panel on; keep the deadline fresh so it gets the full grace
      // period (not an instant blank) once the applet stops blocking.
      _last_activity = now_ms;
    } else if (now_ms - _last_activity > _auto_off_ms) {
      enterSleep(now_ms);
    }
  }

  renderSleepFace(now_ms);
  renderIfDue(now_ms);

  // Rendering is synchronous and a frame can take many ms to compose and flush to
  // the panel (a full-screen modal scrim is the worst case). Polling once more right
  // after the frame keeps that render time from becoming an input-blind gap wide
  // enough to silently drop short taps. This is framework-wide: any applet/modal,
  // however heavy its draw, stays responsive without needing per-screen tuning.
  // Idle cost is nil - sources just report no change. Events caught here paint on
  // the next loop (_dirty), one frame later.
  pumpInput(now_ms);
}

void AppletHost::enterSleep(uint32_t now_ms) {
  if (_display == nullptr || !_display->isOn()) return;
  _slept_at = now_ms;                 // for the wake-to-home decision
  Applet* fg = foreground();
  if (fg != nullptr) fg->onSleep();
  _display->turnOff();
  // A bistable panel holds whatever was last flushed, so the screen keeps showing
  // a UI that is no longer live - and the next press wakes to home, which reads as
  // the screen having been lost. Paint the chosen sleep face over it; the default
  // face is blank, so off still looks off.
  if (_display->isEink()) {
    applySleepRotation();
    paintSleepFace(now_ms);
  }
}

void AppletHost::applySleepRotation() {
  if (_display == nullptr || !_display->supportsOrientation()) return;
  const int target = sleepOrientRotation(_sleep_face, _sleep_orient, _ui_rotation);
  if (target < 0 || target == _ui_rotation) return;
  _display->setDisplayRotation(target);
  rebuildCanvas();
  _sleep_rotated = true;
}

void AppletHost::restoreSleepRotation() {
  if (!_sleep_rotated) return;
  _sleep_rotated = false;
  if (_display == nullptr) return;
  _display->setDisplayRotation(_ui_rotation);
  rebuildCanvas();
}

void AppletHost::paintSleepFace(uint32_t now_ms) {
  if (_display == nullptr) return;
  const SleepScreen* face = sleepScreenAt(_sleep_face);
  if ((int32_t)(now_ms - _sleep_full_at) >= 0) {
    _display->refreshFull();
    _sleep_full_at = now_ms + SLEEP_FULL_REFRESH_MS;
  }
  _canvas.setNow(now_ms);
  _display->startFrame(themedColor(DisplayDriver::DARK));
  // Drivers may ignore startFrame's bkg, so in light mode paint it ourselves -
  // same reason renderIfDue does.
  if (themeSwapped(DisplayDriver::DARK) == DisplayDriver::LIGHT)
    _canvas.fillRect(0, 0, _canvas.width(), _canvas.height(), DisplayDriver::DARK);
  int delay = face != nullptr ? face->draw(_canvas, _ctx) : SLEEP_NEVER;
  _display->endFrame();
  _last_flush_ms = now_ms;
  _sleep_paints++;
  _sleep_has_next = delay >= 0;
  if (_sleep_has_next) {
    uint32_t d = (uint32_t)delay;
    if (d < EINK_MIN_FLUSH_GAP_MS) d = EINK_MIN_FLUSH_GAP_MS;   // no face may busy-flush
    _sleep_next_at = now_ms + d;
  }
}

void AppletHost::renderSleepFace(uint32_t now_ms) {
  if (!_sleep_has_next || _display == nullptr) return;
  if (_display->isOn() || !_display->isEink() || _slept_at == 0) return;
  if ((int32_t)(now_ms - _sleep_next_at) < 0) return;
  paintSleepFace(now_ms);
}

void AppletHost::renderIfDue(uint32_t now_ms) {
  Applet* fg = foreground();
  if (fg == nullptr || _display == nullptr || !_display->isOn()) return;

  bool exclusive = fg->wantsExclusive();
  bool due = exclusive || _dirty || !_has_rendered || now_ms >= _next_render_at;
  if (!due) return;
  // A repaint nothing asked for, on a panel that costs hundreds of ms to flush:
  // hold it to the minimum spacing. Anything the user or the mesh triggered is
  // _dirty and goes straight through, so this only slows the idle re-polling.
  if (!exclusive && _dirty == false && _has_rendered && reducedMotion() &&
      (uint32_t)(now_ms - _last_flush_ms) < EINK_MIN_FLUSH_GAP_MS) return;

#ifdef MISHMESH_INPUT_PROFILE
  uint32_t _pt0 = millis();   // frame compose+flush cost, measured around the whole draw
#endif
  _canvas.setNow(now_ms);
  // Themed background - except in game mode, whose raw 1bpp blits bypass the
  // theme and expect the panel cleared dark. Drivers may ignore startFrame's
  // bkg (SH1106 clears black unconditionally), so in light mode paint the
  // background ourselves through the themed canvas.
  _display->startFrame(exclusive ? UIColor::window_bkg : themedColor(DisplayDriver::DARK));
  if (!exclusive && themeSwapped(DisplayDriver::DARK) == DisplayDriver::LIGHT)
    _canvas.fillRect(0, 0, _canvas.width(), _canvas.height(), DisplayDriver::DARK);
  // Composite an overlay over the applet beneath it. Merge the delays so the
  // underlay keeps animating (clock etc.) behind the overlay's card.
  Applet* under = (fg->isOverlay() && _depth >= 2) ? _stack[_depth - 2] : nullptr;
  int delay;
  if (under != nullptr) {
    int ud = under->onRender(_canvas);
    delay = fg->onRender(_canvas);
    if (ud < 0) ud = 0;
    if (delay < 0 || ud < delay) delay = ud;
  } else {
    delay = fg->onRender(_canvas);
  }
  if (now_ms < _toast_until) {
    int w = _canvas.width(), hh = 14, by = _canvas.height() - hh;
    _canvas.fillRect(0, by, w, hh, DisplayDriver::DARK);
    _canvas.drawRect(0, by, w, hh, DisplayDriver::LIGHT);
    _canvas.drawTextEllipsized(fontBody(), w / 2, by + (hh - _canvas.fontHeight(fontBody())) / 2,
                               w - 4, _toast_msg, DisplayDriver::LIGHT, TextAlign::Center);
    uint32_t rem = _toast_until - now_ms;          // re-render to clear it when it expires
    if (delay < 0 || (uint32_t)delay > rem) delay = (int)rem;
  }
  if (now_ms < _bubble_until) {
    drawBubble(now_ms);
    uint32_t elapsed = now_ms - _bubble_start;
    uint32_t remaining = _bubble_until - now_ms;
    uint32_t wake;
    if (reducedMotion())                      wake = remaining;
    else if (elapsed < BUBBLE_SLIDE_MS)       wake = BUBBLE_TICK_MS;                  // sliding in
    else if (remaining > BUBBLE_SLIDE_MS)     wake = remaining - BUBBLE_SLIDE_MS;     // hold, then wake to slide out
    else                                      wake = BUBBLE_TICK_MS;                  // sliding out (+ final clear)
    if (delay < 0 || (uint32_t)delay > wake) delay = (int)wake;
  }
  if (exclusive) {
    uint32_t interval = 1000u / MISHMESH_GAME_MAX_FLUSH_FPS;
    if (!_has_rendered || (uint32_t)(now_ms - _last_flush_ms) >= interval) {
      _display->endFrame();
      _last_flush_ms = now_ms;
    }
    _next_render_at = now_ms;   // always due next pass; returned delay ignored
  } else {
#ifdef MISHMESH_INPUT_PROFILE
    drawProfileOverlay();
#endif
    _display->endFrame();
    _last_flush_ms = now_ms;
#ifdef MISHMESH_INPUT_PROFILE
    _prof.recordRender(millis() - _pt0);
#endif
    if (delay < 0) delay = 0;
    _next_render_at = now_ms + (uint32_t)delay;
  }
  _has_rendered = true;
  _dirty = false;
}

#ifdef MISHMESH_INPUT_PROFILE
// S<maxStall> R<maxRender> B<blindGaps>  /  p<polled> d<dispatched>, ms. Compare
// p (edges sampled) and d (edges routed to a screen) against your own press
// count: fingers>p = starvation/hardware (watch B climb); p is normally one
// ahead of d because a wake press is sampled but not routed. See InputProfiler
// for the full triage.
void AppletHost::drawProfileOverlay() {
  const mf_font_s* f = fontBody();
  int fh = _canvas.fontHeight(f); if (fh <= 0) fh = 8;
  int w = _canvas.width();
  int bh = fh * 2 + 3;

  char l1[24], l2[24];
  snprintf(l1, sizeof(l1), "S%lu R%lu B%lu", (unsigned long)_prof.maxStall,
           (unsigned long)_prof.maxRender, (unsigned long)_prof.blindGaps);
  snprintf(l2, sizeof(l2), "p%lu d%lu", (unsigned long)_prof.polled,
           (unsigned long)_prof.dispatched);

  _canvas.fillRect(0, 0, w, bh, DisplayDriver::DARK);
  _canvas.drawText(f, 1, 1, l1, DisplayDriver::LIGHT);
  _canvas.drawText(f, 1, 1 + fh + 1, l2, DisplayDriver::LIGHT);
}
#endif

void AppletHost::drawBubble(uint32_t now_ms) {
  const mf_font_s* icon = iconFont();
  const mf_font_s* num  = fontBody();

  char cnt[6];
  if (_bubble_unread > 0) snprintf(cnt, sizeof(cnt), "%u", (unsigned)_bubble_unread);
  else cnt[0] = 0;

  const int iconW = 12, pad = 3, gap = 2, bh = 15;
  int glyphH = _canvas.fontHeight(icon); if (glyphH <= 0) glyphH = 12;
  int cntW = cnt[0] ? _canvas.textWidth(num, cnt) : 0;
  int bw = iconW + (cnt[0] ? gap + cntW : 0) + 2 * pad;
  int baseX = _canvas.width() - 1 - bw;   // 1px margin from the right edge
  const int by = 1;                       // 1px margin from the top edge

  // Slide in from off the right edge, hold, then slide back out the same way.
  uint32_t elapsed = now_ms - _bubble_start;
  uint32_t remaining = _bubble_until - now_ms;
  int travel = bw + 2;
  int slide = 0;
  if (!reducedMotion()) {
    if (elapsed < BUBBLE_SLIDE_MS)
      slide = (int)((uint32_t)travel * (BUBBLE_SLIDE_MS - elapsed) / BUBBLE_SLIDE_MS);
    else if (remaining < BUBBLE_SLIDE_MS)
      slide = (int)((uint32_t)travel * (BUBBLE_SLIDE_MS - remaining) / BUBBLE_SLIDE_MS);
  }
  int bx = baseX + slide;

  _canvas.fillRect(bx, by, bw, bh, DisplayDriver::DARK);       // mask the content behind
  _canvas.drawRoundRect(bx, by, bw, bh, DisplayDriver::LIGHT);
  _canvas.drawGlyph(icon, bx + pad, by + (bh - glyphH) / 2,
                    (uint16_t)Icon::Message, DisplayDriver::LIGHT);
  if (cnt[0])
    _canvas.drawText(num, bx + pad + iconW + gap,
                     by + (bh - _canvas.fontHeight(num)) / 2, cnt, DisplayDriver::LIGHT);
}

}  // namespace mishmesh
