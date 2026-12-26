#ifdef MISHMESH_TCA8418

#include <mishmesh/core/Tca8418Source.h>
#include <Arduino.h>
#include <Wire.h>

namespace mishmesh {

static const uint8_t ADDRESS = 0x34;

enum : uint8_t {
  REG_CFG             = 0x01,
  REG_INT_STAT        = 0x02,
  REG_KEY_LCK_EC      = 0x03,
  REG_KEY_EVENT_A     = 0x04,
  REG_GPIO_INT_STAT_1 = 0x11,
  REG_GPIO_INT_EN_1   = 0x1A,
  REG_KP_GPIO_1       = 0x1D,
  REG_GPI_EM_1        = 0x20,
  REG_GPIO_DIR_1      = 0x23,
  REG_GPIO_INT_LVL_1  = 0x26,
  REG_DEBOUNCE_DIS_1  = 0x29,
};

bool Tca8418Source::writeRegister(uint8_t reg, uint8_t value) {
  _wire.beginTransmission(ADDRESS);
  _wire.write(reg);
  _wire.write(value);
  return _wire.endTransmission() == 0;
}

bool Tca8418Source::readRegister(uint8_t reg, uint8_t& value) {
  _wire.beginTransmission(ADDRESS);
  _wire.write(reg);
  if (_wire.endTransmission(false) != 0) return false;
  if (_wire.requestFrom(ADDRESS, (uint8_t)1) != 1) return false;
  value = (uint8_t)_wire.read();
  return true;
}

bool Tca8418Source::begin() {
  _wire.beginTransmission(ADDRESS);
  if (_wire.endTransmission() != 0) return false;

  // The GPIO registers come in threes: rows 0-7, columns 0-7, columns 8-9.
  static const uint8_t INIT[][4] = {
    { REG_GPIO_DIR_1,     0x00, 0x00, 0x00 },
    { REG_GPI_EM_1,       0xFF, 0xFF, 0xFF },
    { REG_GPIO_INT_LVL_1, 0x00, 0x00, 0x00 },
    { REG_GPIO_INT_EN_1,  0xFF, 0xFF, 0xFF },
    { REG_KP_GPIO_1,      0x0F, 0x07, 0x00 },
    { REG_DEBOUNCE_DIS_1, 0x00, 0x00, 0x00 },
  };
  if (!writeRegister(REG_CFG, 0x00)) return false;
  for (const auto& r : INIT)
    for (uint8_t i = 0; i < 3; i++)
      if (!writeRegister(r[0] + i, r[1 + i])) return false;

  // Drop whatever was pressed before we were listening.
  uint8_t n = 0, unused;
  if (!readRegister(REG_KEY_LCK_EC, n)) return false;
  for (n &= 0x0F; n > 0; n--) readRegister(REG_KEY_EVENT_A, unused);
  for (uint8_t i = 0; i < 3; i++) readRegister(REG_GPIO_INT_STAT_1 + i, unused);
  return writeRegister(REG_INT_STAT, 0x03) && writeRegister(REG_CFG, 0x01);
}

bool Tca8418Source::poll(InputReport& out) {
  const uint32_t now = millis();
  if (_keys.tick(now, out)) return true;
  if (now - _polledAt < POLL_MS) return false;   // the bus is shared with the display

  uint8_t n, ev;
  while (readRegister(REG_KEY_LCK_EC, n) && (n & 0x0F) != 0) {
    if (!readRegister(REG_KEY_EVENT_A, ev)) break;
    const uint8_t code = ev & 0x7F;   // row * 10 + column + 1
    if (code == 0) continue;
    const uint8_t row = (code - 1) / 10, col = (code - 1) % 10;
    if (row > 3 || col > 2) continue;
    if (_keys.onKey("123456789*0#"[row * 3 + col], (ev & 0x80) != 0, now, out)) return true;
  }
  _polledAt = now;
  return false;
}

}  // namespace mishmesh
#endif
