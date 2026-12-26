#include <mishmesh/applets/settings/KeyboardSettingsPanel.h>
#include <mishmesh/core/Canvas.h>
#include <stdio.h>

namespace mishmesh {

int KeyboardSettingsPanel::Model::extraRows() const {
  if (!kb) return 0;
  if (kb->state() == BtKeyboardState::Searching) return kb->foundCount();
  return kb->state() == BtKeyboardState::Pairing && code[0] ? 1 : 0;
}

const char* KeyboardSettingsPanel::Model::label(int i) const {
  if (!kb) return "";
  if (i == 0) return kb->name()[0] ? kb->name() : "Bluetooth";
  if (!isButton(i))
    return kb->state() == BtKeyboardState::Searching ? kb->foundName(i - 1) : "Code, if asked";
  switch (kb->state()) {
    case BtKeyboardState::Unpaired:  return "Find keyboard";
    case BtKeyboardState::Searching:
    case BtKeyboardState::Pairing:   return "Stop";
    default:                         return "Forget";
  }
}

const char* KeyboardSettingsPanel::Model::value(int i) const {
  if (!kb || isButton(i)) return nullptr;
  if (i > 0) return kb->state() == BtKeyboardState::Pairing ? code : nullptr;
  switch (kb->state()) {
    case BtKeyboardState::Unpaired:     return "Not paired";
    case BtKeyboardState::Searching:    return "Searching...";
    case BtKeyboardState::Pairing:      return "Pairing...";
    case BtKeyboardState::Disconnected: return "Away";
    case BtKeyboardState::Connecting:   return "Connecting...";
    case BtKeyboardState::Connected:    return "Connected";
  }
  return "";
}

void KeyboardSettingsPanel::begin(AppletContext& ctx) {
  _model.kb = ctx.app ? ctx.app->btKeyboard() : nullptr;
  _model.code[0] = 0;
  if (ctx.app && ctx.app->blePin() != 0)
    snprintf(_model.code, sizeof(_model.code), "%06lu", (unsigned long)ctx.app->blePin());
  _confirming = false;
  _confirm.reset();
  _list.setRowHeight(14);
  _list.setModel(&_model);
  _list.resetSelection();
  _list.setSelected(_model.count() - 1);
  _shown = _model.kb ? _model.kb->state() : BtKeyboardState::Unpaired;
}

void KeyboardSettingsPanel::onHide() {
  if (_model.kb) _model.kb->stopSearch();
}

// The rows change under the selection as the link moves on. A new state puts it
// back on the button; while searching it stays with the row it was on, so a
// keyboard turning up does not shift what Select is about to do.
void KeyboardSettingsPanel::followState() {
  if (!_model.kb) return;
  const BtKeyboardState st = _model.kb->state();
  if (st == _shown && _list.selected() < _model.count()) return;
  _shown = st;
  _list.setSelected(st == BtKeyboardState::Searching ? 0 : _model.count() - 1);
}

int KeyboardSettingsPanel::renderBody(Canvas& c, int x, int y, int w, int h) {
  followState();
  _list.draw(c, x, y, w, h);
  if (_confirming) {
    _confirm.draw(c, 0, 0, c.width(), c.height());
    return 100;
  }
  return _list.needsAnimation() ? ListMenu::TICK_MS : 500;
}

bool KeyboardSettingsPanel::onInput(InputEvent ev) {
  if (_confirming) {
    if (_confirm.onInput(ev) && _confirm.result() != ConfirmResult::None) {
      if (_confirm.result() == ConfirmResult::Confirmed && _model.kb) _model.kb->forget();
      _confirming = false;
      _confirm.reset();
    }
    return true;
  }
  followState();
  if (_list.onInput(ev)) return true;
  if (ev != InputEvent::Select || !_model.kb) return false;
  const int row = _list.selected();
  if (!_model.isButton(row)) {
    if (row > 0 && _model.kb->state() == BtKeyboardState::Searching) _model.kb->pair(row - 1);
    return true;
  }
  switch (_model.kb->state()) {
    case BtKeyboardState::Unpaired:
      _model.kb->startSearch();
      break;
    case BtKeyboardState::Searching:
    case BtKeyboardState::Pairing:
      _model.kb->stopSearch();
      break;
    default:
      _confirm.configure("Forget keyboard?", 0);
      _confirming = true;
      break;
  }
  return true;
}

KeyboardSettingsPanel& keyboardSettings() {
  static KeyboardSettingsPanel s;
  return s;
}

}  // namespace mishmesh
