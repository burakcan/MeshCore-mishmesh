#pragma once

#include <mishmesh/core/InputSource.h>
#include <mishmesh/core/PadKeyDecoder.h>

class TwoWire;

namespace mishmesh {

// A 3x4 phone keypad behind a TCA8418 I2C matrix controller, wired rows 0-3 and
// columns 0-2 in reading order (1 2 3 / 4 5 6 / 7 8 9 / * 0 #).
class Tca8418Source : public InputSource {
public:
  explicit Tca8418Source(TwoWire& wire) : _wire(wire) {}
  bool begin();   // false when no controller answers
  bool poll(InputReport& out) override;

private:
  static const uint32_t POLL_MS = 10;

  TwoWire& _wire;
  PadKeyDecoder _keys;
  uint32_t _polledAt = 0;

  bool readRegister(uint8_t reg, uint8_t& value);
  bool writeRegister(uint8_t reg, uint8_t value);
};

}  // namespace mishmesh
