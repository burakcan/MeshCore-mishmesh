#pragma once

#include <Arduino.h>

// Only the size matters here: LvPortWeb draws into memory, not to a panel.
namespace lgfx {
class LGFX_Device {
public:
  LGFX_Device(int w, int h) : _w(w), _h(h) {}
  int width() const { return _w; }
  int height() const { return _h; }
private:
  int _w, _h;
};
}  // namespace lgfx
