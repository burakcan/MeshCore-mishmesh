#include <mishmesh/applets/ClockAlertApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/ClockText.h>
#include <mishmesh/text/Fonts.h>

namespace mishmesh {

void ClockAlertApplet::onStart(AppletContext& ctx) {
  _host = ctx.host;
  _app = ctx.app;
  _sound = ctx.sound;
}

void ClockAlertApplet::dismiss() {
  clockService().acknowledge();
  _ringer.stop(_sound);
  if (_host && _host->foreground() == this) _host->pop();
}

int ClockAlertApplet::onRender(Canvas& c) {
  if (!_ringer.poll(_sound, c.now())) { dismiss(); return 0; }

  bool alarm = _kind == ClockEvent::AlarmDue;
  bool pomo  = _kind == ClockEvent::PomodoroBreak ||
               _kind == ClockEvent::PomodoroFocus ||
               _kind == ClockEvent::PomodoroSetDone;
  int w = c.width(), h = c.height();

  const char* title = clockAlertTitle(_kind);
  Icon icon;
  switch (_kind) {
    case ClockEvent::PomodoroBreak:   icon = Icon::Coffee; break;
    case ClockEvent::PomodoroFocus:
    case ClockEvent::PomodoroSetDone: icon = Icon::Tomato; break;
    case ClockEvent::AlarmDue:        icon = Icon::Bell;   break;
    default:                          icon = Icon::Clock;  break;
  }
  c.drawGlyph(iconFont(), w / 2 - 6, 4, (uint16_t)icon, DisplayDriver::LIGHT);
  c.drawText(fontSubtitle(), w / 2, 19, title, DisplayDriver::LIGHT, TextAlign::Center);

  if (_kind == ClockEvent::PomodoroSetDone) {
    // Celebrate: a full session ring of the configured length.
    int n = clockService().pmSetCount();
    int cx = w / 2, cy = 40, r = 12;
    int seg = 360 / n, gap = 10;
    for (int i = 0; i < n; i++)
      c.drawArc(cx, cy, r, 3, i * seg + gap / 2, (i + 1) * seg - gap / 2,
                DisplayDriver::LIGHT);
    c.drawText(fontCaption(), w / 2, h - 7, "Press any key to dismiss",
               DisplayDriver::LIGHT, TextAlign::Center);
    return 250;
  }
  if (pomo) {
    // Break / resume: no numeric readout, just the wording + dismiss hint.
    c.drawText(fontCaption(), w / 2, h - 7, "Press any key to dismiss",
               DisplayDriver::LIGHT, TextAlign::Center);
    return 250;
  }

  char buf[12];
  bool fmt12 = _app && _app->timeFormat12h();
  formatClockAlertDetail(buf, sizeof(buf), _kind, fmt12);
  // fontNum has digits/':' only; a 12h "7:30 PM" needs a face with letters.
  c.drawText((alarm && fmt12) ? fontSubtitle() : fontNum(), w / 2, 33, buf,
             DisplayDriver::LIGHT, TextAlign::Center);
  c.drawText(fontCaption(), w / 2, h - 7, "Press any key to dismiss",
             DisplayDriver::LIGHT, TextAlign::Center);
  return 250;
}

bool ClockAlertApplet::onInput(InputEvent) {
  dismiss();
  return true;   // swallow everything, including Back
}

ClockAlertApplet& clockAlertApplet() {
  static ClockAlertApplet a;
  return a;
}

}  // namespace mishmesh
