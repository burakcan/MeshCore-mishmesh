#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "emoji/EmojiPicker.h"
#include <mishmesh/core/AppletStorage.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Holds a text area to maxBytes of UTF-8, dropping a letter that would cross
// the limit instead of cutting it. Uses the text area's user data.
void limitTextBytes(lv_obj_t* textarea, int maxBytes);
// Bytes left under that limit, -1 when the text area has none.
int textRoom(lv_obj_t* textarea);
// Backspace that removes a whole emoji sequence, not just its last mark.
void deleteBack(lv_obj_t* textarea);

// lv_keyboard with each language's own letter layout (TouchKeymaps): Turkish
// Q, QWERTZ, AZERTY, JCUKEN... Letters that do not fit come up when their base
// key is held. The globe opens LVGL's dropdown of languages; the choice is the
// mono keypad's "kbdl" preference, so both UIs type the same language.
// It sets its own height (portrait re-splits long layouts into four rows);
// the host sets the width.
class Keyboard {
public:
  // multiline adds a newline key; one-line fields give its room to space.
  lv_obj_t* create(lv_obj_t* parent, lv_obj_t* textarea, AppletStorage* storage, Nav* nav, bool multiline);

private:
  static const int MAP_CAP = 64;
  static const int MAX_VARIANTS = 9;

  lv_obj_t* _kb = nullptr;
  lv_obj_t* _languages = nullptr;
  lv_obj_t* _popup = nullptr;
  lv_obj_t* _catcher = nullptr;   // under the open language list
  lv_obj_t* _picker = nullptr;
  lv_obj_t* _parent = nullptr;
  EmojiPicker _emoji;
  lv_obj_t* _ta = nullptr;
  AppletStorage* _storage = nullptr;
  Nav* _nav = nullptr;
  bool _multiline = false;
  bool _held = false;   // a hold opened variants; its lift types nothing
  bool _portrait = false;
  int _layout = 0;
  int _rows = 3;   // letter rows of the current layout and shape

  // lv_keyboard keeps pointers to its maps, so they live here.
  char _keyText[2][288];
  const char* _letterMap[2][MAP_CAP];
  lv_buttonmatrix_ctrl_t _letterCtrl[2][MAP_CAP];
  const char* _symMap[MAP_CAP];
  lv_buttonmatrix_ctrl_t _symCtrl[MAP_CAP];
  char _variantText[MAX_VARIANTS * 5 + 8];
  const char* _variantKeys[MAX_VARIANTS + 2];

  int bottomRow(const char* first, const char** map, lv_buttonmatrix_ctrl_t* ctrl, int m, int c);
  void buildSymbols();
  void buildLetters(int upper);
  void setLayout(int index, bool save);
  void applyShape();
  void key(const char* text);
  void type(const char* text);
  void showVariants(const char* base, const char* variants);
  void closeVariants();
  void closeLanguages();

  static void valueChanged(lv_event_t* e);
  static void longPressed(lv_event_t* e);
  static void variantPicked(lv_event_t* e);
  static void variantDismiss(lv_event_t* e);
  static void popupDeleted(lv_event_t* e);
  static void languagePicked(lv_event_t* e);
  static void languagesDismissed(lv_event_t* e);
  static void emojiDone(void* ctx);
  static void screenResized(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
