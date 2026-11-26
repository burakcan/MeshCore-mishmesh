#include <mishmesh/applets/settings/RepeatAlertPanel.h>
#include <mishmesh/core/Canvas.h>
#include <stdio.h>

namespace mishmesh {

static void intervalStepLabel(int idx, char* out, uint16_t cap) {
  repeatIntervalLabel(REPEAT_EVERY[idx], out, cap);
}
static void stopStepLabel(int idx, char* out, uint16_t cap) {
  repeatStopLabel(REPEAT_STOP[idx], out, cap);
}

const char* RepeatAlertPanel::Model::label(int i) const {
  return i == 0 ? "Every" : "Stop after";
}

const char* RepeatAlertPanel::Model::value(int i) const {
  static char buf[10];
  MessagesConfig c = svc ? svc->getMessagesConfig() : MessagesConfig();
  if (i == 0) repeatIntervalLabel(c.repeatMins, buf, sizeof(buf));
  else        repeatStopLabel(c.repeatStopMins, buf, sizeof(buf));
  return buf;
}

void RepeatAlertPanel::begin(AppletContext& ctx) {
  _svc = ctx.messages;
  _model.svc = _svc;
  _list.setRowHeight(14);
  _list.setModel(&_model);
  _list.resetSelection();   // singleton reuse: setModel skips reset on same-ptr rebind
  _editing = Row::None;
}

int RepeatAlertPanel::renderBody(Canvas& c, int x, int y, int w, int h) {
  _list.draw(c, x, y, w, h);
  if (_editing != Row::None) { _stepper.draw(c, 0, 0, c.width(), c.height()); return 100; }
  return _list.needsAnimation() ? ListMenu::TICK_MS : 500;
}

bool RepeatAlertPanel::onInput(InputEvent ev) {
  if (_editing != Row::None) {
    if (_stepper.onInput(ev)) {
      StepperResult r = _stepper.result();
      if (r != StepperResult::None) {
        if (r == StepperResult::Confirmed && _svc) {
          MessagesConfig cfg = _svc->getMessagesConfig();
          if (_editing == Row::Every) cfg.repeatMins = REPEAT_EVERY[_stepper.value()];
          else                        cfg.repeatStopMins = REPEAT_STOP[_stepper.value()];
          _svc->setMessagesConfig(cfg);
        }
        _editing = Row::None;
        _stepper.reset();
      }
    }
    return true;   // swallow everything while modal
  }

  if (_list.onInput(ev)) return true;
  if (ev == InputEvent::Select) {
    MessagesConfig cfg = _svc ? _svc->getMessagesConfig() : MessagesConfig();
    if (_list.selected() == (int)Row::Every) {
      _stepper.configure("Every", repeatOptionIndex(REPEAT_EVERY, 7, cfg.repeatMins),
                         0, 6, intervalStepLabel);
      _editing = Row::Every;
    } else {
      _stepper.configure("Stop after", repeatOptionIndex(REPEAT_STOP, 5, cfg.repeatStopMins),
                         0, 4, stopStepLabel);
      _editing = Row::StopAfter;
    }
    return true;
  }
  return false;   // Back bubbles
}

RepeatAlertPanel& repeatAlertSettings() {
  static RepeatAlertPanel s;
  return s;
}

}  // namespace mishmesh
