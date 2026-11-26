#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/core/Applet.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Edits are staged in a draft and applied once, when the screen is left.
// Text entry and sheets over it leave the draft alone.
class RadioSettingsScreen {
public:
  // Loads the draft; the shell calls it before pushing the screen.
  void begin(AppServices* app);
  // Applies the draft if it changed.
  void commit();
  lv_obj_t* build(AppServices* app, Nav* nav);

private:
  static const int MAX_REPEAT_ROWS = 8;
  static const int MAX_BW_ROWS = 12;
  // Largest sheet: the presets plus Custom.
  static const int MAX_SHEET_ROWS = 20;
  enum Field : uint8_t { Preset, Freq, Bw, Sf, Cr, Tx, Repeat, FieldCount };

  Nav* _nav = nullptr;
  AppServices* _app = nullptr;
  RadioDraft _draft;
  bool _loaded = false;
  lv_obj_t* _values[FieldCount] = {};
  Field _sheetField = Preset;
  char _bwNames[MAX_BW_ROWS][10] = {};
  char _repeatNames[MAX_REPEAT_ROWS + 1][14] = {};
  const char* _rows[MAX_SHEET_ROWS] = {};
  char _freqText[16] = {};

  void refresh();
  void setValue(Field f);
  void openSheetFor(Field f);
  static void rowClicked(lv_event_t* e);
  static void picked(void* ctx, int row);
  static bool freqDone(void* ctx, const char* text);
  static bool txDone(void* ctx, const char* text);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
