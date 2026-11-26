#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>   // RadioConfig, AppServices

namespace mishmesh {

extern const float RADIO_BW_OPTS[];
extern const int RADIO_BW_COUNT;
static const uint8_t RADIO_SF_MIN = 5, RADIO_SF_MAX = 12, RADIO_CR_MIN = 5, RADIO_CR_MAX = 8;

// Staged radio edits shared by the mono panel and the touch screen. Nothing
// reaches the radio until the owner applies cfg when dirty.
struct RadioDraft {
  RadioConfig cfg = {};
  bool dirty = false;
  int8_t txMax = 22;

  void load(const RadioConfig& c, int8_t txPowerMax);
  void setFrequency(float mhz);   // setters mark dirty only on an actual change
  void setBandwidth(float khz);
  void setSf(uint8_t sf);
  void setCr(uint8_t cr);
  void setTxPower(int dbm);
  void applyPreset(int idx);   // freq/bw/sf/cr only; TX power is left alone
  void setRepeater(bool on);
};

// Row 0 = Off, row i = app.repeatFreqMhz(i - 1). Returns the row the draft is on; -1 when repeat is on at a
// frequency that matches no row.
int repeatRowOf(const RadioConfig& c, const AppServices& app);
// Off restores app.savedRepeatFreq() when > 0; a frequency row stages it and turns repeat on,
// remembering the prior frequency via app.setSavedRepeatFreq(). Re-selecting the active row
// and out-of-range rows are no-ops (draft stays clean).
void applyRepeatRow(RadioDraft& d, int row, AppServices& app);

}  // namespace mishmesh
