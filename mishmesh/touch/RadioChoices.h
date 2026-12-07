#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/core/Applet.h>

namespace mishmesh {
namespace touch {

// Numbered as formatRadioField() counts them.
enum class RadioField : uint8_t { Preset, Freq, Bw, Sf, Cr, Tx };
const char* radioFieldLabel(RadioField f);

// The sheet for a radio field picked from a list: its rows and the current
// one. Preset ends in Custom, which changes nothing.
class RadioChoices {
public:
  static const int MAX_ROWS = 20;

  void list(RadioField f, const RadioConfig& current);
  const char* const* rows() const { return _rows; }
  int count() const { return _count; }
  int checked() const { return _checked; }

private:
  static const int MAX_BW = 12;
  const char* _rows[MAX_ROWS] = {};
  char _bw[MAX_BW][10] = {};
  int _count = 0;
  int _checked = -1;
};

// Typed values; false when the text is not one.
bool parseMhz(const char* text, float& mhz);
bool parseDbm(const char* text, int& dbm);

}  // namespace touch
}  // namespace mishmesh

#endif
