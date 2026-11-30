// mishmesh/applets/ServerLoginApplet.cpp
#include <mishmesh/applets/ServerLoginApplet.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/text/Fonts.h>
#include <mishmesh/applets/MessageThreadApplet.h>
#include <mishmesh/applets/RepeaterManageApplet.h>
#include <string.h>

namespace mishmesh {

void ServerLoginApplet::setTarget(const uint8_t* pubKey, const char* name, Mode mode) {
  memcpy(_pub, pubKey, 6);
  if (name) { copyStr(_name, sizeof(_name), name); }
  else _name[0] = 0;
  _mode = mode;
}

void ServerLoginApplet::onStart(AppletContext& ctx) {
  _host = ctx.host;
  _svc = ctx.contacts;
  _storage = ctx.storage;
  _phase = Phase::Start;
  _submitted = false;
  _login.target(_svc, _storage, _pub, _mode == Mode::Repeater ? ContactKind::Repeater : ContactKind::Room);
}

void ServerLoginApplet::onForeground() {
  // Back-returned from the keypad without an OK -> abort the whole flow.
  if (_phase == Phase::Entering && !_submitted && _host) _host->pop();
}

void ServerLoginApplet::promptPassword() {
  _phase = Phase::Entering;
  _submitted = false;
  _pwBuf[0] = 0;
  const char* title = (_mode == Mode::Repeater) ? "Repeater password" : "Room password";
  keypadApplet().configure(_pwBuf, sizeof(_pwBuf) - 1, title,
                           &ServerLoginApplet::onPwDone, this);
  if (_host) _host->push(&keypadApplet());
}

void ServerLoginApplet::onPwDone(void* ctx, const char* text) {
  auto* self = static_cast<ServerLoginApplet*>(ctx);
  if (text && text != self->_pwBuf) {
    copyStr(self->_pwBuf, sizeof(self->_pwBuf), text);
  }
  self->_submitted = true;
  self->_phase = Phase::WaitingLogin;
  self->_login.submit(self->_pwBuf, self->_host ? self->_host->nowMs() : 0);
}

void ServerLoginApplet::onSuccess() {
  if (_mode == Mode::Repeater) {
    repeaterManageApplet().setTarget(_pub, _name);
    if (_host) _host->replace(&repeaterManageApplet());
    return;
  }
  messageThreadApplet().setTarget(directKey(_pub), _name);
  if (_host) _host->replace(&messageThreadApplet());
}

int ServerLoginApplet::onRender(Canvas& c) {
  const int w = c.width(), h = c.height();

  if (_phase == Phase::Start) {
    // First frame: pick the path (host navigation is safe here, as in
    // NotificationApplet's auto-dismiss).
    ServerLogin::State st = _login.start(c.now());
    if (st == ServerLogin::State::LoggedIn) { onSuccess(); return 0; }
    if (st == ServerLogin::State::NeedPassword) {
      promptPassword();         // -> Entering, keypad now on top
      return 50;
    }
    _submitted = true;
    _phase = Phase::WaitingLogin;
  }

  if (_phase == Phase::Entering) return 200;   // keypad draws itself on top

  // WaitingLogin / AskRemember share this "connecting" card.
  const Font* body = fontBody();
  const Font* cap = fontCaption();
  int lh = c.lineHeight(body);
  const char* fallback = (_mode == Mode::Repeater) ? "Repeater" : "Room";
  c.drawText(body, w / 2, 6, _name[0] ? _name : fallback, DisplayDriver::LIGHT, TextAlign::Center);
  c.drawText(cap, w / 2, 6 + lh + 4, "Logging in...", DisplayDriver::LIGHT, TextAlign::Center);
  c.drawText(cap, w / 2, h - c.lineHeight(cap) - 2, "Back to cancel",
             DisplayDriver::LIGHT, TextAlign::Center);

  if (_phase == Phase::WaitingLogin) {
    switch (_login.poll(c.now())) {
      case ServerLogin::State::LoggedIn:
        if (_login.canRemember()) {
          _remember.configure("Save password?");
          _phase = Phase::AskRemember;
          return 100;
        }
        onSuccess();
        return 0;
      case ServerLogin::State::Rejected:
        if (_host) _host->postToast("Login failed");
        promptPassword();       // let them re-enter
        return 50;
      case ServerLogin::State::NoReply:
        if (_host) { _host->postToast("No response"); _host->pop(); }
        return 0;
      default:
        return 150;
    }
  }

  // AskRemember: overlay the confirm dialog atop the card.
  _remember.draw(c, 0, 0, w, h);
  return 100;
}

bool ServerLoginApplet::onInput(InputEvent ev) {
  if (_phase == Phase::AskRemember) {
    if (_remember.onInput(ev)) {
      ConfirmResult r = _remember.result();
      if (r != ConfirmResult::None) {
        if (r == ConfirmResult::Confirmed) _login.remember();
        onSuccess();
      }
    }
    return true;   // modal: swallow input while the dialog is up
  }
  return false;    // WaitingLogin: let Back bubble so the host pops us (cancel)
}

ServerLoginApplet& serverLoginApplet() {
  static ServerLoginApplet s_serverLogin;
  return s_serverLogin;
}

}  // namespace mishmesh
