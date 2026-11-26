// mishmesh/applets/ChannelShareApplet.cpp
#include "ChannelShareApplet.h"
#include <mishmesh/core/ChatSettings.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/text/Fonts.h>
#include <string.h>

namespace mishmesh {

void ChannelShareApplet::setTarget(const ConvoKey& key, const char* name) {
  _key = key;
  copyStr(_name, sizeof(_name), name ? name : "");
}

void ChannelShareApplet::onStart(AppletContext& ctx) {
  _svc = ctx.messages;
  _showKey = false;
  _keyHex[0] = 0;
  if (_svc) _svc->channelKeyHex(_key, _keyHex, sizeof(_keyHex));
  buildUri();
  _qr.build(_uri);
}

void ChannelShareApplet::buildUri() { channelShareUri(_name, _keyHex, _uri, sizeof(_uri)); }

int ChannelShareApplet::onRender(Canvas& c) {
  const int w = c.width(), h = c.height();
  // No title bar: the QR (or key) takes a square off the short edge and the
  // channel name + toggle hint fill what is left - a column beside it in
  // landscape, a band underneath in portrait, where splitting sideways would
  // leave them no width at all.
  const bool stacked = h > w;
  const int side = stacked ? w : h;
  const int rightX = stacked ? 0 : side + 3;
  const int rightY = stacked ? side + 3 : 0;
  const bool hasRight = rightX < w && rightY < h;

  if (!_keyHex[0]) {
    c.drawText(fontBody(), side / 2, side / 2 - 4, "No key",
               DisplayDriver::LIGHT, TextAlign::Center);
  } else if (_showKey) {
    c.drawTextWrapped(fontBody(), 1, 2, side - 2, _keyHex, DisplayDriver::LIGHT);
  } else if (_qr.valid()) {
    _qr.draw(c, 0, 0, side, side);
  } else {
    c.drawText(fontBody(), side / 2, side / 2 - 4, "QR too big",
               DisplayDriver::LIGHT, TextAlign::Center);
  }

  if (hasRight) {
    Canvas right = c.region(rightX, rightY, w - rightX, h - rightY);
    int ry = 2;
    if (_name[0])
      ry = right.drawTextWrapped(fontBody(), 1, ry, right.width() - 2, _name,
                                 DisplayDriver::LIGHT) + 4;
    const char* hint = _showKey ? "Center to show QR" : "Center to show key";
    right.drawTextWrapped(fontCaption(), 1, ry, right.width() - 2, hint,
                          DisplayDriver::LIGHT);
  }
  return 500;
}

bool ChannelShareApplet::onInput(InputEvent ev) {
  if (ev == InputEvent::Select) { _showKey = !_showKey; return true; }
  return false;   // Back bubbles -> host pops
}

ChannelShareApplet& channelShareApplet() {
  static ChannelShareApplet a;
  return a;
}

}  // namespace mishmesh
