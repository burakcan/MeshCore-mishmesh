#ifdef MISHMESH_TOUCH_UI

#include "RadioSettingsScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <mishmesh/applets/settings/RadioFormat.h>
#include <mishmesh/applets/settings/RadioPresets.h>

namespace mishmesh {
namespace touch {

void RadioSettingsScreen::begin(AppServices* app) {
  _app = app;
  RadioConfig c = {};
  _loaded = app != nullptr && app->radioConfig(c);
  if (_loaded) _draft.load(c, app->txPowerMax());
  else _draft = RadioDraft();
}

void RadioSettingsScreen::commit() {
  if (_app == nullptr || !_loaded || !_draft.dirty) return;
  _app->setRadioConfig(_draft.cfg);
  _draft.dirty = false;
}

lv_obj_t* RadioSettingsScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Radio", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  bool hasRepeater = app != nullptr && app->repeatFreqCount() > 0;
  for (int f = 0; f < FieldCount; f++) {
    _values[f] = nullptr;
    if (f == Repeat && !hasRepeater) continue;
    if (f == Freq || f == Tx || f == Repeat) groupGap(list);
    lv_obj_t* row = settingsRow(list, f == Repeat ? "Repeater" : radioFieldLabel((RadioField)f), rowClicked, this, true);
    lv_obj_set_user_data(row, (void*)(uintptr_t)f);
    _values[f] = rowValue(row);
    setValue((Field)f);
  }
  return scr;
}

void RadioSettingsScreen::setValue(Field f) {
  if (_values[f] == nullptr) return;
  char buf[24];
  const RadioConfig& c = _draft.cfg;
  switch (f) {
    case Preset: {
      int p = matchPreset(c.freqMhz, c.bwKhz, c.sf, c.cr);
      setText(_values[f], p >= 0 ? PRESETS[p].name : "Custom");
      return;
    }
    case Tx:
      formatTxPower(buf, sizeof(buf), c.txPowerDbm, _app != nullptr ? _app->txPaTable() : nullptr);
      break;
    case Repeat:
      formatRepeater(buf, sizeof(buf), c);
      break;
    default:
      formatRadioField(buf, sizeof(buf), f, c);
      break;
  }
  setText(_values[f], buf);
}

void RadioSettingsScreen::refresh() {
  for (int f = 0; f < FieldCount; f++) setValue((Field)f);
}

void RadioSettingsScreen::rowClicked(lv_event_t* e) {
  RadioSettingsScreen* self = (RadioSettingsScreen*)lv_event_get_user_data(e);
  Field f = (Field)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (self->_app == nullptr) return;
  if (f == Freq) {
    snprintf(self->_freqText, sizeof(self->_freqText), "%g", (double)self->_draft.cfg.freqMhz);
    self->_nav->openTextEntry("Frequency (MHz)", self->_freqText, 10, freqDone, self, true);
  } else if (f == Tx) {
    snprintf(self->_freqText, sizeof(self->_freqText), "%d", (int)self->_draft.cfg.txPowerDbm);
    const char* title = self->_app->txPaTable() != nullptr ? "Chip power (dBm)" : "TX power (dBm)";
    self->_nav->openTextEntry(title, self->_freqText, 4, txDone, self, true);
  } else {
    self->openSheetFor(f);
  }
}

void RadioSettingsScreen::openSheetFor(Field f) {
  _sheetField = f;
  if (f != Repeat) {
    _choices.list((RadioField)f, _draft.cfg);
    _nav->openSheet(_choices.rows(), _choices.count(), picked, this, _choices.checked());
    return;
  }
  int count = _app->repeatFreqCount();
  if (count > MAX_REPEAT_ROWS) count = MAX_REPEAT_ROWS;
  snprintf(_repeatNames[0], sizeof(_repeatNames[0]), "Off");
  _rows[0] = _repeatNames[0];
  for (int i = 0; i < count; i++) {
    snprintf(_repeatNames[i + 1], sizeof(_repeatNames[i + 1]), "%.3f MHz", (double)_app->repeatFreqMhz(i));
    _rows[i + 1] = _repeatNames[i + 1];
  }
  _nav->openSheet(_rows, count + 1, picked, this, repeatRowOf(_draft.cfg, *_app));
}

void RadioSettingsScreen::picked(void* ctx, int row) {
  RadioSettingsScreen* self = (RadioSettingsScreen*)ctx;
  switch (self->_sheetField) {
    case Preset:
      if (row < self->_choices.count() - 1) self->_draft.applyPreset(row);
      break;
    case Bw:
      if (row < RADIO_BW_COUNT) self->_draft.setBandwidth(RADIO_BW_OPTS[row]);
      break;
    case Sf: self->_draft.setSf(RADIO_SF_MIN + row); break;
    case Cr: self->_draft.setCr(RADIO_CR_MIN + row); break;
    case Repeat: applyRepeatRow(self->_draft, row, *self->_app); break;
    default: break;
  }
  self->refresh();
}

// Text entry replaces this screen's widgets, so done stores and the rebuild shows it.
bool RadioSettingsScreen::freqDone(void* ctx, const char* text) {
  float mhz;
  if (!parseMhz(text, mhz)) return false;
  ((RadioSettingsScreen*)ctx)->_draft.setFrequency(mhz);
  return true;
}

bool RadioSettingsScreen::txDone(void* ctx, const char* text) {
  int dbm;
  if (!parseDbm(text, dbm)) return false;
  ((RadioSettingsScreen*)ctx)->_draft.setTxPower(dbm);
  return true;
}

void RadioSettingsScreen::backClicked(lv_event_t* e) {
  ((RadioSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
