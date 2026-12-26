#pragma once

#include <mishmesh/core/SettingsPanel.h>
#include <mishmesh/core/BtKeyboard.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/ConfirmDialog.h>

namespace mishmesh {

// Finds, pairs and forgets the Bluetooth keyboard.
class KeyboardSettingsPanel : public SettingsPanel {
public:
  const char* title() const override { return "Keyboard"; }
  void begin(AppletContext& ctx) override;
  void onHide() override;
  int  renderBody(Canvas& c, int x, int y, int w, int h) override;
  bool onInput(InputEvent ev) override;
  bool modalActive() const override { return _confirming; }

  const ListModel& modelForTest() const { return _model; }

private:
  struct Model : ListModel {
    BtKeyboard* kb = nullptr;
    char code[12] = {0};      // empty when the device has none to show
    int extraRows() const;    // between the status row and the button
    int count() const override { return 2 + extraRows(); }
    const char* label(int i) const override;
    const char* value(int i) const override;
    bool isButton(int i) const override { return i == count() - 1; }
  } _model;

  ListMenu      _list;
  ConfirmDialog _confirm;
  bool          _confirming = false;
  BtKeyboardState _shown = BtKeyboardState::Unpaired;   // state the selection was placed for

  void followState();
};

KeyboardSettingsPanel& keyboardSettings();

}  // namespace mishmesh
