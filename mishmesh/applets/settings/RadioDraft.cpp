#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <math.h>

namespace mishmesh {

const float RADIO_BW_OPTS[] = {7.8f, 10.4f, 15.6f, 20.8f, 31.25f, 41.7f, 62.5f, 125.0f, 250.0f, 500.0f};
const int RADIO_BW_COUNT = (int)(sizeof(RADIO_BW_OPTS) / sizeof(RADIO_BW_OPTS[0]));

void RadioDraft::load(const RadioConfig& c, int8_t txPowerMax) {
  cfg = c; txMax = txPowerMax; dirty = false;
}

void RadioDraft::setFrequency(float mhz) {
  if (mhz < 150.0f) mhz = 150.0f; else if (mhz > 2500.0f) mhz = 2500.0f;
  if (cfg.freqMhz == mhz) return;
  cfg.freqMhz = mhz; dirty = true;
}
void RadioDraft::setBandwidth(float khz) {
  if (cfg.bwKhz == khz) return;
  cfg.bwKhz = khz; dirty = true;
}
void RadioDraft::setSf(uint8_t sf) {
  if (cfg.sf == sf) return;
  cfg.sf = sf; dirty = true;
}
void RadioDraft::setCr(uint8_t cr) {
  if (cfg.cr == cr) return;
  cfg.cr = cr; dirty = true;
}
void RadioDraft::setTxPower(int dbm) {
  if (dbm < -9) dbm = -9; else if (dbm > txMax) dbm = txMax;
  if (cfg.txPowerDbm == (int8_t)dbm) return;
  cfg.txPowerDbm = (int8_t)dbm; dirty = true;
}
void RadioDraft::setRepeater(bool on) {
  if (cfg.repeater == on) return;
  cfg.repeater = on; dirty = true;
}

void RadioDraft::applyPreset(int idx) {
  if (idx < 0 || idx >= PRESET_COUNT) return;
  const RadioPreset& p = PRESETS[idx];
  if (cfg.freqMhz == p.freq && cfg.bwKhz == p.bw && cfg.sf == p.sf && cfg.cr == p.cr) return;
  cfg.freqMhz = p.freq; cfg.bwKhz = p.bw; cfg.sf = p.sf; cfg.cr = p.cr;
  dirty = true;
}

int repeatRowOf(const RadioConfig& c, const AppServices& app) {
  if (!c.repeater) return 0;
  int n = app.repeatFreqCount();
  for (int i = 0; i < n; i++) {
    if (fabsf(app.repeatFreqMhz(i) - c.freqMhz) < 0.001f) return i + 1;
  }
  return -1;
}

void applyRepeatRow(RadioDraft& d, int row, AppServices& app) {
  if (row < 0 || row > app.repeatFreqCount()) return;
  if (row == 0) {
    if (!d.cfg.repeater) return;
    float s = app.savedRepeatFreq();
    if (s > 0.0f) d.setFrequency(s);
    d.setRepeater(false);
    return;
  }
  if (repeatRowOf(d.cfg, app) == row) return;
  if (!d.cfg.repeater) app.setSavedRepeatFreq(d.cfg.freqMhz);
  d.setFrequency(app.repeatFreqMhz(row - 1));
  d.setRepeater(true);
}

}  // namespace mishmesh
