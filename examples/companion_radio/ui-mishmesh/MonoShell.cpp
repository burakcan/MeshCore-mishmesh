#ifndef MISHMESH_TOUCH_UI

#include "MonoShell.h"
#include "target.h"   // display, board pins
#include <mishmesh/applets/NotificationApplet.h>
#include <mishmesh/applets/ClockAlertApplet.h>
#include <mishmesh/applets/ContactsFullApplet.h>
#include <mishmesh/core/UiPrefs.h>
#ifdef MISHMESH_HAS_TOUCH
  #include <mishmesh/core/GatedSource.h>
#endif
#ifdef MISHMESH_TCA8418
  #include <Wire.h>
  #include <mishmesh/core/Tca8418Source.h>
#endif

#ifdef MISHMESH_HAS_TOUCH
// The panel's driver reports logical (UI_ZOOM-scaled) coordinates.
static bool readTouchPanel(void*, int& x, int& y) { return display.readTouch(x, y); }
static uint32_t uiMillis() { return millis(); }
static bool panelOn(void* host) { return ((mishmesh::AppletHost*)host)->isDisplayOn(); }
#endif

void MonoShell::begin(DisplayDriver* display, const mishmesh::AppletContext& ctx,
                      const Settings& s, void (*busy)(void*), void* busyCtx) {
  _messages = ctx.messages;
  _host = new mishmesh::AppletHost(display, ctx);
  // A panel flush blocks this loop for hundreds of ms, and the sequencer only
  // ends a note when it is ticked - so without this a note that falls due mid
  // flush plays until the flush finishes, and the one after it starts late.
  _host->setBusyHook(busy, busyCtx);
  _host->setInputMountRotation(MISHMESH_INPUT_MOUNT_ROTATION);
  _host->setInputRotation(mishmesh::uiPrefs().effectiveInputRotation());
  _host->setAutoOffMillis(s.autoOffMs);
  _host->setSleepScreen(s.sleepScreen);
  _host->setSleepOrientation(s.sleepOrientation);
  _host->setWakeHomeMillis(s.wakeHomeMs);
  _host->setUiRotation(mishmesh::uiPrefs().rotation());

  _menu = new mishmesh::AppMenuApplet();
  _lock = new mishmesh::LockApplet();
  _home = new mishmesh::HomeApplet();
  _home->setMenu(_menu);
  _home->setLock(_lock);
  if (s.onboarding) {
    _onboard = new mishmesh::OnboardingApplet();
    _onboard->configure(onboardingDone, this);
    _host->setRoot(_onboard);
  } else {
    _host->setRoot(_home);
  }
  addInputSources();
}

void MonoShell::onboardingDone(void* self) {
  MonoShell* shell = (MonoShell*)self;
  // replace(), not setRoot(): setRoot no-ops while the wizard is the foreground root
  // (_depth != 0). replace() swaps the root in place and re-renders. The wizard leaks
  // intentionally (setup-only, one instance).
  if (shell->_home) shell->_host->replace(shell->_home);
}

void MonoShell::addInputSources() {
#ifdef UI_HAS_JOYSTICK
  // Wio Tracker L1 buttons are active-low (pull-up), hence reverse=true.
  mishmesh::DirectionalMap dirMap;
  _joystick = new mishmesh::DirectionalSource(
      JOYSTICK_UP, JOYSTICK_DOWN, JOYSTICK_LEFT, JOYSTICK_RIGHT, JOYSTICK_PRESS, dirMap, 1000, /*reverse*/true);
  _joystick->begin();
  _host->addSource(_joystick);

  mishmesh::GestureMap backMap;
  backMap.click = mishmesh::InputEvent::Back;
  backMap.longPress = mishmesh::InputEvent::BackLong;
  _backBtn = new mishmesh::ButtonGestureSource(PIN_BACK_BTN, backMap, 1000, /*reverse*/true);
  _backBtn->begin();
  _host->addSource(_backBtn);
#elif defined(MISHMESH_HAS_TOUCH)
  mishmesh::TouchTransform tt;
#ifdef MISHMESH_TOUCH_SWAP_XY
  tt.swapXY = true;
#endif
#ifdef MISHMESH_TOUCH_MIRROR_X
  tt.mirrorX = true;
#endif
#ifdef MISHMESH_TOUCH_MIRROR_Y
  tt.mirrorY = true;
#endif
  // Only the Wake button and messages light the panel; touch and Back are dead
  // while it is off.
  _touch = new mishmesh::TouchGestureSource(readTouchPanel, nullptr, uiMillis, tt);
  _touch->setGate(panelOn, _host);
  _host->addSource(_touch);

  mishmesh::GestureMap backMap;
  backMap.click = mishmesh::InputEvent::Back;
  backMap.longPress = mishmesh::InputEvent::BackLong;
  _backBtn = new mishmesh::ButtonGestureSource(MISHMESH_BACK_BTN_PIN, backMap, 1000, /*reverse*/true);
  _backBtn->begin();
  _host->addSource(new mishmesh::GatedSource(_backBtn, panelOn, _host));
#else
#ifdef UI_HAS_ROTARY_INPUT
  _rotary = new mishmesh::RotarySource(&rotary_input);
  _rotary->begin();
  _host->addSource(_rotary);

  mishmesh::GestureMap pressMap;
  pressMap.click = mishmesh::InputEvent::Select;
  pressMap.longPress = mishmesh::InputEvent::Back;
  pressMap.doubleClick = mishmesh::InputEvent::Select;
  _pressBtn = new mishmesh::ExistingButtonGestureSource(&rotary_btn, pressMap);
  _pressBtn->begin();
  _host->addSource(_pressBtn);

#if defined(PIN_USER_BTN)
  mishmesh::GestureMap userMap;
  userMap.click = mishmesh::InputEvent::NavRight;
  userMap.longPress = mishmesh::InputEvent::Back;
  _userBtn = new mishmesh::ExistingButtonGestureSource(&user_btn, userMap);
  _userBtn->begin();
  _host->addSource(_userBtn);
#endif
#if defined(PIN_BACK_BTN)
  mishmesh::GestureMap backMap;
  backMap.click = mishmesh::InputEvent::Back;
  backMap.longPress = mishmesh::InputEvent::BackLong;
  _backBtn = new mishmesh::ExistingButtonGestureSource(&back_btn, backMap);
  _backBtn->begin();
  _host->addSource(_backBtn);
#endif
#else
  mishmesh::GestureMap userMap;
  userMap.click = mishmesh::InputEvent::NavDown;
  userMap.doubleClick = mishmesh::InputEvent::Select;
  userMap.longPress = mishmesh::InputEvent::Back;
  _userBtn = new mishmesh::ButtonGestureSource(PIN_USER_BTN, userMap, 1000, /*reverse*/true);
  _userBtn->begin();
  _host->addSource(_userBtn);
#endif
#endif
#ifdef MISHMESH_TCA8418
  static mishmesh::Tca8418Source keypad(Wire);
  if (keypad.begin()) _host->addSource(&keypad);
#endif
}

void MonoShell::showMessageAlert(const mishmesh::ConvoKey& c, mishmesh::MsgAlert how) {
  if (how == mishmesh::MsgAlert::Bubble) {
    _host->postBubble(_messages->totalNotifyUnread());
    return;
  }
  mishmesh::notificationApplet().raise(_messages, c);
  if (how == mishmesh::MsgAlert::WakeAndBanner) _host->wakeDisplay();
  if (_host->foreground() != &mishmesh::notificationApplet())
    _host->push(&mishmesh::notificationApplet());
}

void MonoShell::showClockAlert(mishmesh::ClockEvent ev) {
  mishmesh::clockAlertApplet().raise(ev);
  if (!_host->isDisplayOn()) _host->wakeDisplay();
  if (_host->foreground() != &mishmesh::clockAlertApplet())
    _host->push(&mishmesh::clockAlertApplet());
  _host->requestRender();
}

void MonoShell::showContactsFull(uint16_t used, uint16_t max) {
  mishmesh::contactsFullApplet().raise(used, max);
  if (!_host->isDisplayOn()) _host->wakeDisplay();
  if (_host->foreground() != &mishmesh::contactsFullApplet())
    _host->push(&mishmesh::contactsFullApplet());
  _host->requestRender();
}

#endif
