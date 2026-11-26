#pragma once

#include <stdint.h>

namespace mishmesh {

struct AppletStorage;
struct AppletRegistration;

// Cross-cutting UI preferences: battery indicator style and the Home screen's
// left/right quick-action shortcuts. Values are cached in RAM and persisted
// via AppletStorage ("uibatt", "battcal", "qa_l", "qa_r"). Quick actions are stored as
// the applet's registered label string so no registry changes are needed; an
// unresolvable label falls back to the slot default (Contacts / Messages).
// begin(nullptr) is valid (host tests, headless): defaults apply, sets no-op.
class UiPrefs {
public:
  enum class BattMode : uint8_t { Gauge = 0, Percent = 1, Voltage = 2 };

  static const int SLOT_LEFT = 0;
  static const int SLOT_RIGHT = 1;
  static const int LABEL_CAP = 17;   // stored label + NUL (registry labels are short)

  // defaultDark is what the theme falls back to when nothing is stored yet:
  // an OLED reads best light-on-black, e-ink the other way round.
  void begin(AppletStorage* s, bool defaultDark = true);

  BattMode battMode() const { return _battMode; }
  void     setBattMode(BattMode m);           // persists "uibatt"

  int  battCalPercent() const { return _battCal; }   // 50..150, 100 = no trim
  void setBattCalPercent(int pct);            // clamps, persists "battcal"

  // The raw configured label (stored value, else the slot default).
  const char* quickActionLabel(int slot) const;
  void setQuickAction(int slot, const char* label);
  // Resolve against Placement::AppMenu registrations: configured label first,
  // slot default second, nullptr when neither exists in this build.
  const AppletRegistration* quickAction(int slot) const;

  // Display theme: dark (light-on-black, the default) or inverted "light"
  // mode. Canvas resolves every color through this ("uithm").
  bool darkMode() const { return _dark; }
  void setDarkMode(bool on);

  // Whole-number magnification of the whole UI on panels that support it: 1 fits
  // the most on screen, 2 halves the canvas and doubles everything ("uiscl").
  int  uiScale() const { return _uiScale; }
  void setUiScale(int mult);

  // Panel orientation as quarter turns clockwise from the variant's default
  // landscape ("uirot"): 0 landscape, 1 portrait, 2 landscape upside down,
  // 3 portrait upside down. Odd values are the portrait pair.
  static const int ROTATIONS = 4;
  int  rotation() const { return _rotation; }
  void setRotation(int quarters);

  // How far to turn the joystick, as quarter turns. INPUT_AUTO follows the
  // display, which is what anyone rotating the screen wants; an explicit value
  // is there for a board whose controls are not mounted with the panel ("uiinr").
  static const int INPUT_AUTO = -1;
  int  inputRotation() const { return _inputRot; }        // INPUT_AUTO or 0..3
  void setInputRotation(int quartersOrAuto);
  int  effectiveInputRotation() const {                   // resolved against the display
    return _inputRot == INPUT_AUTO ? _rotation : _inputRot;
  }

  // Backlight level 0..255 for panels with a dimmable one (touch UI slider,
  // "uibl"). Mono's three-step brightness is a separate NodePrefs setting.
  static const int BACKLIGHT_MIN = 8;   // below this the panel reads as off
  int  backlight() const { return _backlight; }
  void setBacklight(int level);
  // Speaker volume 0..100 where the sound output has a fine one ("uivol").
  int  volume() const { return _volumePct; }
  void setVolume(int pct);
  // Touch UI: the panel going off locks it behind slide-to-unlock ("uilck").
  bool lockScreen() const { return _lock; }
  void setLockScreen(bool on);

  // Touch home shortcuts: AppsScreen::App ids (kept as plain ints so core does
  // not include touch headers), or SHORTCUT_NONE for an empty slot ("uihs").
  static constexpr int TOUCH_SHORTCUTS = 3;
  static constexpr int SHORTCUT_NONE = -1;
  static constexpr int TOUCH_APP_COUNT = 8;   // must match AppsScreen::App
  int  touchShortcut(int slot) const;
  void setTouchShortcut(int slot, int app);
  void resetTouchShortcuts();

  void resetForTest();

private:
  AppletStorage* _st = nullptr;
  BattMode _battMode = BattMode::Gauge;
  int      _battCal = 100;
  bool _dark = true;
  int  _uiScale = 2;      // Large: the compact canvas is opt-in
  int  _rotation = 0;
  int  _inputRot = INPUT_AUTO;
  char _qa[2][LABEL_CAP] = {{0}, {0}};
  int  _backlight = 153;
  int  _volumePct = 60;
  bool _lock = true;
  int8_t _hs[TOUCH_SHORTCUTS] = {0, 1, SHORTCUT_NONE};
};

UiPrefs& uiPrefs();

}  // namespace mishmesh
