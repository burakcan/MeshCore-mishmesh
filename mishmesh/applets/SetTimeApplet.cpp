#include <mishmesh/applets/SetTimeApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/text/Fonts.h>
#include <stdio.h>

namespace mishmesh {

// MONTHS is shared from TimeFormat.h (single definition in TimeFormat.cpp).

void SetTimeApplet::buildOrder() {
  int d0 = Day, d1 = Month, d2 = Year;
  if (_dateFmt == DateFormat::MDY) { d0 = Month; d1 = Day; d2 = Year; }
  else if (_dateFmt == DateFormat::YMD) { d0 = Year; d1 = Month; d2 = Day; }
  else                             { d0 = Day; d1 = Month; d2 = Year; }   // DMY, DMonY
  _order[0] = d0; _order[1] = d1; _order[2] = d2;
  _order[3] = Hour; _order[4] = Minute;
}

void SetTimeApplet::configure(AppServices* app) {
  _app = app;
  _offset = app ? app->tzOffsetMinutes() : 0;
  _dateFmt = (DateFormat)(app ? app->dateFormat() : 0);
  buildOrder();
  uint32_t e = app ? app->epochSeconds() : 0;
  if (e == 0) e = 1767225600u;   // 2026-01-01 00:00 UTC fallback when clock unset
  _lt = applyTz(e, _offset);
  _field = 0;
}

void SetTimeApplet::step(int delta) {
  // Field and TimeField share ordering.
  stepLocalTime(_lt, (TimeField)activeField(), delta);
}

bool SetTimeApplet::onInput(InputEvent ev) {
  switch (ev) {
    case InputEvent::NavLeft:  _field = (_field + FIELD_COUNT - 1) % FIELD_COUNT; return true;
    case InputEvent::NavRight: _field = (_field + 1) % FIELD_COUNT; return true;
    case InputEvent::NavUp:    step(+1); return true;
    case InputEvent::NavDown:  step(-1); return true;
    case InputEvent::Select:
      _lt.second = 0;
      if (_app) _app->setEpochSeconds(composeUtc(_lt, _offset));
      if (_host) _host->pop();
      return true;
    default:
      return false;   // Back/Cancel bubble -> host pops
  }
}

int SetTimeApplet::onRender(Canvas& c) {
  int w = c.width(), h = c.height();
  int fh = c.fontHeight(fontBody());
  c.drawText(fontBody(), w / 2, 2, "Set date & time",
             DisplayDriver::LIGHT, TextAlign::Center);

  // Field text, indexed by logical Field, rendered to match the chosen format.
  bool nameMonth = (_dateFmt == DateFormat::DMonY);
  char s[FIELD_COUNT][6];
  snprintf(s[Day], sizeof(s[Day]), nameMonth ? "%u" : "%02u", _lt.day);
  if (nameMonth)
    snprintf(s[Month], sizeof(s[Month]), "%s",
             (_lt.month >= 1 && _lt.month <= 12) ? MONTHS[_lt.month - 1] : "");
  else
    snprintf(s[Month], sizeof(s[Month]), "%02u", _lt.month);
  snprintf(s[Year],   sizeof(s[Year]),   "%u",   _lt.year);
  snprintf(s[Hour],   sizeof(s[Hour]),   "%02u", _lt.hour);
  snprintf(s[Minute], sizeof(s[Minute]), "%02u", _lt.minute);

  auto drawField = [&](int x, int y, const char* t, bool sel) -> int {
    int tw = c.textWidth(fontBody(), t);
    if (sel) c.fillRect(x - 1, y - 1, tw + 2, fh + 2, DisplayDriver::LIGHT);
    c.drawText(fontBody(), x, y, t, sel ? DisplayDriver::DARK : DisplayDriver::LIGHT,
               TextAlign::Left);
    return tw;
  };
  auto sepW = [&](const char* t) { return c.textWidth(fontBody(), t); };

  const char* dsep = nameMonth ? " " : _dateFmt == DateFormat::YMD ? "-" : "/";
  int dateY = h / 2 - fh - 1;
  int timeY = h / 2 + 3;

  // Date line: three fields in display order, packed with separators, centered.
  int dw = 0;
  for (int i = 0; i < 3; i++) { dw += sepW(s[_order[i]]); if (i < 2) dw += sepW(dsep); }
  int x = (w - dw) / 2;
  for (int i = 0; i < 3; i++) {
    x += drawField(x, dateY, s[_order[i]], _field == i);
    if (i < 2) { c.drawText(fontBody(), x, dateY, dsep, DisplayDriver::LIGHT, TextAlign::Left); x += sepW(dsep); }
  }

  // Time line: HH:MM, packed, centered.
  int tw = sepW(s[_order[3]]) + sepW(":") + sepW(s[_order[4]]);
  x = (w - tw) / 2;
  x += drawField(x, timeY, s[_order[3]], _field == 3);
  c.drawText(fontBody(), x, timeY, ":", DisplayDriver::LIGHT, TextAlign::Left); x += sepW(":");
  x += drawField(x, timeY, s[_order[4]], _field == 4);

  c.drawText(fontBody(), w / 2, h - fh, "Select to save",
             DisplayDriver::LIGHT, TextAlign::Center);
  return 500;
}

SetTimeApplet& setTimeApplet() {
  static SetTimeApplet s;
  return s;
}

}  // namespace mishmesh
