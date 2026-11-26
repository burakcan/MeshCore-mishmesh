#include <mishmesh/applets/settings/RadioSettingsPanel.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/applets/settings/RadioFormat.h>
#include <mishmesh/applets/RadioValuePickerApplet.h>
#include <mishmesh/applets/RadioPresetPickerApplet.h>
#include <mishmesh/applets/KeypadApplet.h>
#include <mishmesh/applets/RepeaterApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <stdio.h>
#include <stdlib.h>

namespace mishmesh {

const char* RadioSettingsPanel::Model::label(int i) const {
  switch (i) {
    case 0: return "Preset";
    case 1: return "Frequency";
    case 2: return "Bandwidth";
    case 3: return "Spreading factor";
    case 4: return "Coding rate";
    case 5: return "Transmit power";
    default: return "Repeater";
  }
}

const char* RadioSettingsPanel::Model::value(int i) const {
  if (!cfg) return "";
  switch (i) {
    case 0: {
      int m = matchPreset(cfg->freqMhz, cfg->bwKhz, cfg->sf, cfg->cr);
      return m >= 0 ? PRESETS[m].name : "Custom";
    }
    case 5:
      return formatTxPower(vbuf, sizeof(vbuf), cfg->txPowerDbm, app ? app->txPaTable() : nullptr);
    case 1: case 2: case 3: case 4:
      return formatRadioField(vbuf, sizeof(vbuf), i, *cfg);
    default:   // Repeater: Off, or the active off-grid frequency
      return formatRepeater(vbuf, sizeof(vbuf), *cfg);
  }
}

void RadioSettingsPanel::begin(AppletContext& ctx) {
  _app = ctx.app;
  _host = ctx.host;
  RadioConfig c;
  if (!_app || !_app->radioConfig(c)) {
    c = {915.0f, 250.0f, 10, 5, 20, false};   // fallback when the seam is unavailable
  }
  _draft.load(c, _app ? _app->txPowerMax() : 22);
  _model.cfg = &_draft.cfg;
  _model.app = _app;
  _list.setRowHeight(14);
  _list.setModel(&_model);
  _list.resetSelection();
}

void RadioSettingsPanel::onHide() {
  if (_draft.dirty && _app) { _app->setRadioConfig(_draft.cfg); _draft.dirty = false; }
}

int RadioSettingsPanel::renderBody(Canvas& c, int x, int y, int w, int h) {
  _list.draw(c, x, y, w, h);
  return _list.needsAnimation() ? ListMenu::TICK_MS : 1000;
}

void RadioSettingsPanel::stageFrequency(float mhz) { _draft.setFrequency(mhz); }
void RadioSettingsPanel::stageBandwidth(float khz) { _draft.setBandwidth(khz); }
void RadioSettingsPanel::stageSf(uint8_t sf) { _draft.setSf(sf); }
void RadioSettingsPanel::stageCr(uint8_t cr) { _draft.setCr(cr); }
void RadioSettingsPanel::stageTxPower(int dbm) { _draft.setTxPower(dbm); }
void RadioSettingsPanel::stageRepeater(bool on) { _draft.setRepeater(on); }
void RadioSettingsPanel::stagePreset(int idx) { _draft.applyPreset(idx); }

void RadioSettingsPanel::onFreqDone(void* ctx, const char* text) {
  RadioSettingsPanel* self = (RadioSettingsPanel*)ctx;
  if (text && text[0]) self->stageFrequency((float)atof(text));
}
void RadioSettingsPanel::onTxDone(void* ctx, const char* text) {
  RadioSettingsPanel* self = (RadioSettingsPanel*)ctx;
  if (text && text[0]) self->stageTxPower(atoi(text));
}

void RadioSettingsPanel::editFrequency() {
  snprintf(_scratch, sizeof(_scratch), "%g", _draft.cfg.freqMhz);
  keypadApplet().configureNumeric(_scratch, sizeof(_scratch) - 1, "Frequency (MHz)",
                                  &RadioSettingsPanel::onFreqDone, this);
  if (_host) _host->push(&keypadApplet());
}
void RadioSettingsPanel::editTxPower() {
  snprintf(_scratch, sizeof(_scratch), "%d", (int)_draft.cfg.txPowerDbm);
  // Behind a PA the number typed is the chip drive level, not the output.
  const char* title = (_app && _app->txPaTable()) ? "Chip power (dBm)" : "TX power (dBm)";
  keypadApplet().configureNumeric(_scratch, sizeof(_scratch) - 1, title,
                                  &RadioSettingsPanel::onTxDone, this);
  if (_host) _host->push(&keypadApplet());
}

bool RadioSettingsPanel::onInput(InputEvent ev) {
  if (_list.onInput(ev)) return true;
  if (ev != InputEvent::Select) return false;   // Back bubbles -> commit happens in onHide
  switch (_list.selected()) {
    case 0:
      radioPresetPickerApplet().configure(this);
      if (_host) _host->push(&radioPresetPickerApplet());
      return true;
    case 1: editFrequency(); return true;
    case 2:
      radioValuePickerApplet().configure(this, RadioField::Bandwidth, "Bandwidth");
      if (_host) _host->push(&radioValuePickerApplet());
      return true;
    case 3:
      radioValuePickerApplet().configure(this, RadioField::SF, "Spreading factor");
      if (_host) _host->push(&radioValuePickerApplet());
      return true;
    case 4:
      radioValuePickerApplet().configure(this, RadioField::CR, "Coding rate");
      if (_host) _host->push(&radioValuePickerApplet());
      return true;
    case 5: editTxPower(); return true;
    default:
      repeaterApplet().configure(this);
      if (_host) _host->push(&repeaterApplet());
      return true;
  }
}

RadioSettingsPanel& radioSettings() {
  static RadioSettingsPanel s;
  return s;
}

}  // namespace mishmesh
