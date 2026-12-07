#ifdef MISHMESH_TOUCH_UI

#include "RadioChoices.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/applets/settings/RadioPresets.h>

namespace mishmesh {
namespace touch {

static const char* const SF_NAMES[] = {"SF5", "SF6", "SF7", "SF8", "SF9", "SF10", "SF11", "SF12"};
static const char* const CR_NAMES[] = {"CR5", "CR6", "CR7", "CR8"};

const char* radioFieldLabel(RadioField f) {
  static const char* const LABELS[] = {"Preset", "Frequency", "Bandwidth", "Spreading factor", "Coding rate",
                                       "TX power"};
  return LABELS[(int)f];
}

void RadioChoices::list(RadioField f, const RadioConfig& c) {
  _count = 0;
  _checked = -1;
  switch (f) {
    case RadioField::Preset:
      for (int i = 0; i < PRESET_COUNT && i < MAX_ROWS - 1; i++) _rows[_count++] = PRESETS[i].name;
      _checked = matchPreset(c.freqMhz, c.bwKhz, c.sf, c.cr);
      if (_checked < 0 || _checked >= _count) _checked = _count;
      _rows[_count++] = "Custom";
      break;
    case RadioField::Bw:
      for (int i = 0; i < RADIO_BW_COUNT && i < MAX_BW; i++) {
        snprintf(_bw[i], sizeof(_bw[i]), "%g kHz", (double)RADIO_BW_OPTS[i]);
        _rows[_count++] = _bw[i];
        if (fabsf(RADIO_BW_OPTS[i] - c.bwKhz) < 0.05f) _checked = i;
      }
      break;
    case RadioField::Sf:
      for (int i = 0; i <= RADIO_SF_MAX - RADIO_SF_MIN; i++) _rows[_count++] = SF_NAMES[i];
      _checked = (int)c.sf - RADIO_SF_MIN;
      break;
    case RadioField::Cr:
      for (int i = 0; i <= RADIO_CR_MAX - RADIO_CR_MIN; i++) _rows[_count++] = CR_NAMES[i];
      _checked = (int)c.cr - RADIO_CR_MIN;
      break;
    default:
      break;
  }
}

static bool onlySpaces(const char* p) {
  while (*p == ' ') p++;
  return *p == '\0';
}

bool parseMhz(const char* text, float& mhz) {
  char* end = nullptr;
  double v = strtod(text, &end);
  if (end == text || !onlySpaces(end) || !(v > 0) || !isfinite(v)) return false;
  mhz = (float)v;
  return true;
}

bool parseDbm(const char* text, int& dbm) {
  char* end = nullptr;
  long v = strtol(text, &end, 10);
  if (end == text || !onlySpaces(end)) return false;
  dbm = (int)v;
  return true;
}

}  // namespace touch
}  // namespace mishmesh

#endif
