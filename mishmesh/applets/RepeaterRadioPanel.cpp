// mishmesh/applets/RepeaterRadioPanel.cpp
#include <mishmesh/applets/RepeaterRadioPanel.h>
#include <mishmesh/applets/AppletChrome.h>
#include <mishmesh/applets/RadioValuePickerApplet.h>
#include <mishmesh/applets/RadioPresetPickerApplet.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/applets/settings/RadioFormat.h>
#include <mishmesh/applets/KeypadApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/text/Fonts.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

namespace mishmesh {

static const int N = 6;    // field count; Save button is at index N in the ListMenu

void RepeaterRadioPanel::setTarget(const uint8_t* pubKey, const char* name) {
  setTargetFields(_pub, _name, sizeof(_name), pubKey, name);
}

void RepeaterRadioPanel::stageFrequency(float mhz) { _radio.setFrequency(mhz); }
void RepeaterRadioPanel::stageBandwidth(float khz) { _radio.setBandwidth(khz); }
void RepeaterRadioPanel::stageSf(uint8_t sf) { _radio.setSf(sf); }
void RepeaterRadioPanel::stageCr(uint8_t cr) { _radio.setCr(cr); }
void RepeaterRadioPanel::stageTxPower(int dbm) { _radio.setTxPower(dbm); }
void RepeaterRadioPanel::stagePreset(int i) {
  if (i < 0 || i >= PRESET_COUNT) return;
  _radio.setModem(PRESETS[i].freq, PRESETS[i].bw, PRESETS[i].sf, PRESETS[i].cr);
}

uint32_t RepeaterRadioPanel::now() const { return _host ? _host->nowMs() : 0; }

void RepeaterRadioPanel::onStart(AppletContext& ctx) {
  _host = ctx.host; _svc = ctx.contacts; _app = ctx.app;
  _view.setRowHeight(14);
  _view.setModel(this);
  _view.resetSelection();
  _phase = Phase::List;
  _radio.begin(_svc, _pub, now());
  if (_host) _host->requestRender();
}

void RepeaterRadioPanel::onForeground() {
  if (_phase == Phase::Editing) _phase = Phase::List;   // returned from picker/keypad
}

void RepeaterRadioPanel::onEditDone(void* ctx, const char* text) {
  auto* self = static_cast<RepeaterRadioPanel*>(ctx);
  if (!text) return;
  if (self->_editField == 1) self->stageFrequency((float)atof(text));
  else if (self->_editField == 5) self->stageTxPower(atoi(text));
}

int RepeaterRadioPanel::onRender(Canvas& c) {
  const int w = c.width(), h = c.height();
  const Font* cap = fontCaption();
  const Font* body = fontBody();
  int caph = c.lineHeight(cap);

  _radio.poll(c.now());
  const RemoteRadio::Phase rp = _radio.phase();

  int bh = drawTopBar(c, _bar, "Radio", _app, w);
  int top = bh + 1, bottom = h - caph - 1;

  // Loading screen: while fetching, show a centered "Loading..." and skip the form.
  if (rp == RemoteRadio::Phase::Loading) {
    c.drawTextCentered(body, 0, top, w, bottom - top, "Loading...", DisplayDriver::LIGHT);
  } else {
    // Field rows + a Save button row (model-driven; see label()/value()/isButton()).
    _view.draw(c, 0, top, w, bottom - top);
  }

  const char* status = "";
  if (rp == RemoteRadio::Phase::Saving) status = "Saving...";
  else if (_radio.saveFailed()) status = "Save failed";
  else if (_radio.needsReboot()) status = "Saved - reboot to apply";
  else if (_radio.dirty()) status = "Select Save to apply";
  c.drawText(cap, 2, bottom, status, DisplayDriver::LIGHT, TextAlign::Left);

  if (_phase == Phase::Confirm) _confirm.draw(c, 0, 0, w, h);

  if (rp != RemoteRadio::Phase::Ready) return 150;
  // Re-render fast while the ListMenu highlight bar / marquee animates, else
  // navigation between rows crawls one step per idle tick.
  return _view.needsAnimation() ? ListMenu::TICK_MS : 500;
}

bool RepeaterRadioPanel::onInput(InputEvent ev) {
  if (_phase == Phase::Confirm) {
    if (_confirm.onInput(ev)) {
      ConfirmResult r = _confirm.result();
      if (r == ConfirmResult::Confirmed) { if (_host) _host->pop(); }
      else if (r == ConfirmResult::Cancelled) _phase = Phase::List;
    }
    return true;
  }

  // ListMenu owns NavUp/Down focus movement; Save button is at index N.
  if (_view.onInput(ev)) { if (_host) _host->requestRender(); return true; }

  if (ev == InputEvent::Select) {
    int f = _view.selected();
    if (f == N) {
      _radio.save(now());
      if (_host) _host->requestRender();
      return true;
    }   // Save button
    switch (f) {
      case 0: radioPresetPickerApplet().configure(this); _phase = Phase::Editing;
              if (_host) _host->push(&radioPresetPickerApplet()); return true;
      case 1: _editField = 1; _scratch[0] = 0;
              keypadApplet().configureNumeric(_scratch, sizeof(_scratch) - 1, "Frequency (MHz)", &RepeaterRadioPanel::onEditDone, this);
              _phase = Phase::Editing; if (_host) _host->push(&keypadApplet()); return true;
      case 2: radioValuePickerApplet().configure(this, RadioField::Bandwidth, "Bandwidth"); _phase = Phase::Editing;
              if (_host) _host->push(&radioValuePickerApplet()); return true;
      case 3: radioValuePickerApplet().configure(this, RadioField::SF, "Spreading factor"); _phase = Phase::Editing;
              if (_host) _host->push(&radioValuePickerApplet()); return true;
      case 4: radioValuePickerApplet().configure(this, RadioField::CR, "Coding rate"); _phase = Phase::Editing;
              if (_host) _host->push(&radioValuePickerApplet()); return true;
      case 5: _editField = 5; _scratch[0] = 0;
              keypadApplet().configureNumeric(_scratch, sizeof(_scratch) - 1, "TX power (dBm)", &RepeaterRadioPanel::onEditDone, this);
              _phase = Phase::Editing; if (_host) _host->push(&keypadApplet()); return true;
    }
    return true;
  }

  if (ev == InputEvent::Back && _radio.dirty()) {
    _confirm.configure("Discard changes?"); _phase = Phase::Confirm; return true;
  }
  return false;   // clean Back bubbles
}

RepeaterRadioPanel& repeaterRadioPanel() {
  static RepeaterRadioPanel s_radio;
  return s_radio;
}

}  // namespace mishmesh
