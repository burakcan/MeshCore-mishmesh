// mishmesh/applets/RepeaterRadioPanel.h
#pragma once
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/RemoteRadio.h>
#include <mishmesh/applets/settings/RadioStaging.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/applets/settings/RadioFormat.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/ConfirmDialog.h>
#include <mishmesh/widgets/StatusBar.h>

namespace mishmesh {

// Edits a remote repeater's radio params over the CLI channel. Implements
// RadioStagingTarget so it reuses RadioPreset/ValuePickerApplet. Fetches via
// `get radio`/`get tx`; saves via `set radio f bw sf cr` (reboot to apply) then
// `set tx dbm`. Launch-only (pushed from the Settings hub's Radio row). Host-safe.
class RepeaterRadioPanel : public Applet, public RadioStagingTarget, public ListModel {
public:
  RepeaterRadioPanel() : Applet("Radio") {}
  void setTarget(const uint8_t* pubKey, const char* name);
  void onStart(AppletContext& ctx) override;
  void onForeground() override;
  int  onRender(Canvas& c) override;
  bool onInput(InputEvent ev) override;

  // RadioStagingTarget
  const RadioConfig& stagedConfig() const override { return _radio.config(); }
  void stageFrequency(float mhz) override;
  void stageBandwidth(float khz) override;
  void stageSf(uint8_t sf) override;
  void stageCr(uint8_t cr) override;
  void stageTxPower(int dbm) override;
  void stagePreset(int presetIndex) override;
  void stageRepeater(bool) override {}   // repeater's off-grid repeat is a separate panel

  float freqForTest() const { return _radio.config().freqMhz; }
  int   txForTest() const { return _radio.config().txPowerDbm; }
  bool  radioDirtyForTest() const { return _radio.radioDirty(); }
  bool  txDirtyForTest() const { return _radio.txDirty(); }
  int   focusForTest() const { return _view.selected(); }   // list focus (Save at 6)

  // ListModel (6 radio field rows + Save button at 6)
  int count() const override { return 7; }
  const char* label(int i) const override {
    static const char* L[7] = { "Preset", "Frequency", "Bandwidth", "Spread factor",
                                "Coding rate", "TX power", "Save" };
    return (i >= 0 && i < 7) ? L[i] : "";
  }
  const char* value(int i) const override {
    const RadioConfig& c = _radio.config();
    if (i == 0) { int m = matchPreset(c.freqMhz, c.bwKhz, c.sf, c.cr);
                  return m >= 0 ? PRESETS[m].name : "Custom"; }
    if (i >= 1 && i <= 5) return formatRadioField(_vbuf, sizeof(_vbuf), i, c);
    return nullptr;   // Save row
  }
  bool isButton(int i) const override { return i == 6; }

private:
  enum class Phase : uint8_t { List, Editing, Confirm };

  AppletHost*      _host = nullptr;
  ContactsService* _svc = nullptr;
  AppServices*     _app = nullptr;
  uint8_t  _pub[6] = {0};
  char     _name[32] = {0};
  RemoteRadio _radio;
  StatusBar _bar;
  Phase    _phase = Phase::List;
  int      _editField = -1;             // 1 = freq, 5 = tx (keypad edits)
  char     _scratch[16] = {0};
  ListMenu _view;
  mutable char _vbuf[24];   // scratch for value() (radio-field formatting)
  ConfirmDialog _confirm;

  static void onEditDone(void* ctx, const char* text);
  uint32_t now() const;
};

RepeaterRadioPanel& repeaterRadioPanel();

}  // namespace mishmesh
