#ifdef MISHMESH_TOUCH_UI

#include "Keyboard.h"
#include "Theme.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ThreadLogic.h>
#include <mishmesh/text/KeyboardLayouts.h>
#include <mishmesh/text/TouchKeymaps.h>

namespace mishmesh {
namespace touch {

// Control keys are Lucide glyphs, drawn through the key font's fallback.
static const char* const SHIFT = theme::icon(theme::Icon::Shift);
static const char* const BKSP = theme::icon(theme::Icon::Backspace);
static const char* const GLOBE = theme::icon(theme::Icon::Globe);
static const char* const ENTER = theme::icon(theme::Icon::Enter);
static const char EMOJI[] = "\xF0\x9F\x99\x82";
static const char SYMBOLS[] = "?123";
static const char LETTERS[] = "abc";
static const char SPACE[] = " ";

// Letters type when the finger lifts, so holding one can offer its variants
// instead.
static const lv_buttonmatrix_ctrl_t L =
    (lv_buttonmatrix_ctrl_t)(1 | LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_CLICK_TRIG);
static const lv_buttonmatrix_ctrl_t K = (lv_buttonmatrix_ctrl_t)(1 | LV_BUTTONMATRIX_CTRL_NO_REPEAT);
static const lv_buttonmatrix_ctrl_t C = (lv_buttonmatrix_ctrl_t)(1 | LV_KEYBOARD_CTRL_BUTTON_FLAGS);
// Backspace repeats while held.
static const lv_buttonmatrix_ctrl_t B = (lv_buttonmatrix_ctrl_t)(1 | LV_BUTTONMATRIX_CTRL_CHECKED);
static const lv_buttonmatrix_ctrl_t S = (lv_buttonmatrix_ctrl_t)4;

static const char* const SYMBOL_MAP[] = {
  "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
  "@", "#", "&", "-", "+", "(", ")", "/", ":", ";", "\n",
  "!", "?", "'", "\"", "*", "_", "%", "=", BKSP, "\n",
  LETTERS, GLOBE, EMOJI, ",", SPACE, ".", ""};
static const lv_buttonmatrix_ctrl_t SYMBOL_CTRL[] = {
  K, K, K, K, K, K, K, K, K, K,
  K, K, K, K, K, K, K, K, K, K,
  K, K, K, K, K, K, K, K, B,
  C, C, C, K, S, K};

static const int POPUP_KEY = 34;
static const int POPUP_H = 40;
static const int LIST_MAX_H = 150;
static const int BOTTOM_ROW_H = 36;
static const int LANDSCAPE_H = 140;
static const int LANDSCAPE_KEYS = 12;
// At 240 px wide, ten keys with 2 px gaps and edges come out 21-22 px; the
// landscape 4 px would leave them under 20. Longer rows split (touchKeyRows).
static const int PORTRAIT_KEYS = 10;
static const int PORTRAIT_ROW_H = 32;

// Key labels in Inter, then Lucide for the control glyphs, then emoji for the
// emoji key. The font structs are const, so the chain is built on copies.
static const lv_font_t* keyFont() {
  static lv_font_t text, icons;
  static bool ready = false;
  if (!ready) {
    icons = *theme::iconFont(16);
    icons.fallback = theme::font(theme::Type::Body)->fallback;
    text = *theme::font(theme::Type::Body);
    text.fallback = &icons;
    ready = true;
  }
  return &text;
}

static void limitInsert(lv_event_t* e) {
  // One insert is in flight at a time, so one buffer serves every field.
  static char fit[256];
  lv_obj_t* ta = (lv_obj_t*)lv_event_get_target(e);
  const char* ins = (const char*)lv_event_get_param(e);
  if (ins == nullptr || ins[0] == '\0') return;
  // Deleting comes through here too, as a one-byte LV_KEY_DEL.
  if (ins[1] == '\0' && (ins[0] == LV_KEY_DEL || ins[0] == LV_KEY_BACKSPACE)) return;
  int limit = (int)(intptr_t)lv_event_get_user_data(e);
  int room = limit - (int)strlen(lv_textarea_get_text(ta));
  if ((int)strlen(ins) <= room) return;
  int n = room > 0 ? utf8FitLen(ins, room < (int)sizeof(fit) - 1 ? room : (int)sizeof(fit) - 1) : 0;
  memcpy(fit, ins, n);
  fit[n] = '\0';
  lv_textarea_set_insert_replace(ta, fit);
}

void limitTextBytes(lv_obj_t* ta, int maxBytes) {
  lv_obj_set_user_data(ta, (void*)(intptr_t)maxBytes);
  lv_obj_add_event_cb(ta, limitInsert, LV_EVENT_INSERT, (void*)(intptr_t)maxBytes);
}

int textRoom(lv_obj_t* ta) {
  int limit = (int)(intptr_t)lv_obj_get_user_data(ta);
  return limit > 0 ? limit - (int)strlen(lv_textarea_get_text(ta)) : -1;
}

// The codepoint just before the cursor, 0 at the start.
// The cursor counts letters, not bytes; walk the UTF-8 to it.
static uint32_t charBeforeCursor(lv_obj_t* ta) {
  const uint8_t* p = (const uint8_t*)lv_textarea_get_text(ta);
  uint32_t pos = lv_textarea_get_cursor_pos(ta);
  if (pos == 0) return 0;
  uint32_t c = 0;
  for (uint32_t i = 0; i < pos && *p; i++) {
    int len = *p >= 0xF0 ? 4 : *p >= 0xE0 ? 3 : *p >= 0xC0 ? 2 : 1;
    c = len == 1 ? *p : (uint32_t)(*p & (0x3F >> (len - 1)));
    for (int k = 1; k < len && p[k]; k++) c = (c << 6) | (p[k] & 0x3F);
    p += len;
  }
  return c;
}

static bool emojiMark(uint32_t c) {
  return c == 0xFE0F || c == 0xFE0E || c == 0x20E3 || (c >= 0x1F3FB && c <= 0x1F3FF) ||
         (c >= 0xE0020 && c <= 0xE007F);
}

// One press takes a whole emoji: its invisible variation, skin-tone and
// keycap marks, and anything joined to it by a zero-width joiner.
void deleteBack(lv_obj_t* ta) {
  for (;;) {
    uint32_t c = charBeforeCursor(ta);
    if (c == 0) return;
    lv_textarea_delete_char(ta);
    if (emojiMark(c)) continue;
    if (charBeforeCursor(ta) == 0x200D) {
      lv_textarea_delete_char(ta);
      continue;
    }
    return;
  }
}

lv_obj_t* Keyboard::create(lv_obj_t* parent, lv_obj_t* textarea, AppletStorage* storage, Nav* nav,
                           bool multiline) {
  _ta = textarea;
  _storage = storage;
  _nav = nav;
  _multiline = multiline;
  _held = false;
  _popup = nullptr;
  _catcher = nullptr;
  _picker = nullptr;
  _parent = parent;
  _portrait = portrait();

  _kb = lv_keyboard_create(parent);
  // Our keys are not LVGL's symbols, so LVGL's own key handling cannot read them.
  lv_obj_remove_event_cb(_kb, lv_keyboard_def_event_cb);
  lv_obj_add_event_cb(_kb, valueChanged, LV_EVENT_VALUE_CHANGED, this);
  lv_obj_add_event_cb(_kb, longPressed, LV_EVENT_LONG_PRESSED, this);
  lv_obj_set_style_text_font(_kb, keyFont(), LV_PART_ITEMS);
  buildSymbols();
  lv_keyboard_set_textarea(_kb, _ta);

  // The globe's language list: LVGL's dropdown, its own button out of sight.
  _languages = lv_dropdown_create(parent);
  lv_obj_add_flag(_languages, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_FLOATING));
  lv_obj_remove_flag(_languages, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_opa(_languages, LV_OPA_TRANSP, 0);
  lv_obj_set_size(_languages, 180, 1);
  lv_dropdown_set_dir(_languages, LV_DIR_TOP);
  static char names[400];
  int o = 0;
  for (int i = 0; i < kbdLayoutCount(); i++)
    o += snprintf(names + o, sizeof(names) - o, "%s%s", i ? "\n" : "", kbdLayoutAt(i).name);
  lv_dropdown_set_options(_languages, names);
  lv_obj_set_style_max_height(lv_dropdown_get_list(_languages), LIST_MAX_H, 0);
  lv_obj_add_event_cb(_languages, languagePicked, LV_EVENT_VALUE_CHANGED, this);

  char code[8] = {0};
  int index = 0;
  if (_storage != nullptr && _storage->load("kbdl", (uint8_t*)code, sizeof(code) - 1) > 0) {
    index = kbdLayoutIndexByCode(code);
    if (index < 0) index = 0;
  }
  setLayout(index, false);
  lv_obj_add_event_cb(lv_obj_get_screen(parent), screenResized, LV_EVENT_SIZE_CHANGED, this);
  return _kb;
}

// The bottom row ends in a newline key where text can span lines; elsewhere
// space takes its room. Sending or finishing is the screen's header button.
int Keyboard::bottomRow(const char* first, const char** map, lv_buttonmatrix_ctrl_t* ctrl, int m, int c) {
  const char* keys[] = {first, GLOBE, EMOJI, ",", SPACE, ".", ENTER};
  const lv_buttonmatrix_ctrl_t widths[] = {C, C, C, K, (lv_buttonmatrix_ctrl_t)(_multiline ? S : S + 1), K, C};
  for (int k = 0; k < (_multiline ? 7 : 6); k++) {
    map[m++] = keys[k];
    ctrl[c++] = widths[k];
  }
  map[m] = "";
  return c;
}

void Keyboard::buildSymbols() {
  int m = 0, c = 0;
  // Everything but the bottom row, which bottomRow() finishes.
  for (; SYMBOL_MAP[m] != LETTERS; m++) {
    _symMap[m] = SYMBOL_MAP[m];
    if (strcmp(SYMBOL_MAP[m], "\n") != 0) _symCtrl[c] = SYMBOL_CTRL[c], c++;
  }
  bottomRow(LETTERS, _symMap, _symCtrl, m, c);
  lv_keyboard_set_map(_kb, LV_KEYBOARD_MODE_SPECIAL, _symMap, _symCtrl);
}

// The language's letter rows; shift and backspace close the last.
void Keyboard::buildLetters(int upper) {
  const TouchKeymap& k = touchKeymap(kbdLayoutAt(_layout).code);
  const char** map = _letterMap[upper];
  lv_buttonmatrix_ctrl_t* ctrl = _letterCtrl[upper];
  int counts[4];
  int rows = touchKeyRows(k, upper, _portrait ? PORTRAIT_KEYS : LANDSCAPE_KEYS, counts);
  const char* const* text = upper ? k.upper : k.lower;
  char* p = _keyText[upper];
  snprintf(p, sizeof(_keyText[upper]), "%s %s %s", text[0], text[1], text[2]);
  int m = 0, c = 0;
  for (int r = 0; r < rows; r++) {
    bool last = r == rows - 1;
    if (last) {
      map[m++] = SHIFT;
      ctrl[c++] = C;
    }
    for (int n = 0; n < counts[r] && *p; n++) {
      map[m++] = p;
      ctrl[c++] = L;
      while (*p && *p != ' ') p++;
      if (*p) *p++ = '\0';
    }
    if (last) {
      map[m++] = BKSP;
      ctrl[c++] = B;
    }
    map[m++] = "\n";
  }
  _rows = rows;
  bottomRow(SYMBOLS, map, ctrl, m, c);
  lv_keyboard_set_map(_kb, upper ? LV_KEYBOARD_MODE_TEXT_UPPER : LV_KEYBOARD_MODE_TEXT_LOWER, map, ctrl);
}

void Keyboard::setLayout(int index, bool save) {
  _layout = index;
  buildLetters(0);
  buildLetters(1);
  applyShape();
  const KbdLayout& l = kbdLayoutAt(index);
  if (save && _storage != nullptr) _storage->save("kbdl", (const uint8_t*)l.code, (uint8_t)strlen(l.code));
  lv_dropdown_set_selected(_languages, (uint32_t)index);
  lv_keyboard_set_mode(_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
}

// Portrait gives each letter row (and the bottom row) PORTRAIT_ROW_H.
void Keyboard::applyShape() {
  int h = LANDSCAPE_H;
  if (_portrait) {
    int gap = theme::space(0);
    lv_obj_set_style_pad_all(_kb, gap, 0);
    lv_obj_set_style_pad_gap(_kb, gap, 0);
    h = (_rows + 1) * PORTRAIT_ROW_H + (_rows + 2) * gap;
  } else {
    // The theme's Keyboard style applies again.
    static const lv_style_prop_t PADS[] = {LV_STYLE_PAD_TOP, LV_STYLE_PAD_BOTTOM, LV_STYLE_PAD_LEFT,
                                           LV_STYLE_PAD_RIGHT, LV_STYLE_PAD_ROW, LV_STYLE_PAD_COLUMN};
    for (lv_style_prop_t p : PADS) lv_obj_remove_local_style_prop(_kb, p, 0);
  }
  lv_obj_set_height(_kb, h);
  if (_picker != nullptr) lv_obj_set_height(_picker, h);
}

// A rotation: the letter rows re-split for the new width; the mode, the text
// and the emoji picker stay as they are. Popups sized for the old shape go.
void Keyboard::screenResized(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  if (portrait() == self->_portrait) return;
  self->_portrait = !self->_portrait;
  self->closeVariants();
  self->closeLanguages();
  self->buildLetters(0);
  self->buildLetters(1);
  self->applyShape();
}

// A clear, full-screen layer on the screen: it catches taps around whatever
// sits on it, and goes with the screen.
static lv_obj_t* fullScreenLayer(lv_obj_t* scr) {
  lv_obj_t* layer = box(scr);
  lv_obj_add_flag(layer, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_FLOATING | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_size(layer, lv_display_get_horizontal_resolution(nullptr), lv_display_get_vertical_resolution(nullptr));
  lv_obj_set_pos(layer, -lv_obj_get_style_pad_left(scr, LV_PART_MAIN), -lv_obj_get_style_pad_top(scr, LV_PART_MAIN));
  return layer;
}

void Keyboard::type(const char* text) {
  lv_textarea_add_text(_ta, text);
  // Shift is one letter long.
  if (lv_keyboard_get_mode(_kb) == LV_KEYBOARD_MODE_TEXT_UPPER) lv_keyboard_set_mode(_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
}

void Keyboard::key(const char* text) {
  lv_keyboard_mode_t mode = lv_keyboard_get_mode(_kb);
  if (strcmp(text, SHIFT) == 0) {
    lv_keyboard_set_mode(_kb, mode == LV_KEYBOARD_MODE_TEXT_LOWER ? LV_KEYBOARD_MODE_TEXT_UPPER
                                                                  : LV_KEYBOARD_MODE_TEXT_LOWER);
  } else if (strcmp(text, BKSP) == 0) {
    deleteBack(_ta);
  } else if (strcmp(text, SYMBOLS) == 0) {
    lv_keyboard_set_mode(_kb, LV_KEYBOARD_MODE_SPECIAL);
  } else if (strcmp(text, LETTERS) == 0) {
    lv_keyboard_set_mode(_kb, LV_KEYBOARD_MODE_TEXT_LOWER);
  } else if (strcmp(text, GLOBE) == 0) {
    // Opens upward from just above the globe, over the keys: there is no
    // room for it above the keyboard.
    lv_obj_align_to(_languages, _kb, LV_ALIGN_BOTTOM_LEFT, theme::space(2), -BOTTOM_ROW_H);
    // The dropdown takes no focus, so it cannot notice a tap elsewhere; a
    // clear layer under its list does.
    _catcher = fullScreenLayer(lv_obj_get_screen(_kb));
    lv_obj_add_event_cb(_catcher, languagesDismissed, LV_EVENT_CLICKED, this);
    lv_dropdown_open(_languages);
  } else if (strcmp(text, EMOJI) == 0) {
    // Built on first use: most messages never open it. It takes the
    // keyboard's place in the parent's layout.
    if (_picker == nullptr) {
      _picker = _emoji.create(_parent, _ta, emojiDone, this);
      lv_obj_move_to_index(_picker, lv_obj_get_index(_kb) + 1);
      lv_obj_set_size(_picker, lv_obj_get_style_width(_kb, LV_PART_MAIN), lv_obj_get_style_height(_kb, LV_PART_MAIN));
    }
    _emoji.shown();
    lv_obj_add_flag(_kb, LV_OBJ_FLAG_HIDDEN);
    fadeShow(_picker, true);
  } else if (strcmp(text, ENTER) == 0) {
    lv_textarea_add_char(_ta, '\n');
  } else {
    type(text);
  }
}

void Keyboard::emojiDone(void* ctx) {
  Keyboard* self = (Keyboard*)ctx;
  lv_obj_add_flag(self->_picker, LV_OBJ_FLAG_HIDDEN);
  fadeShow(self->_kb, true);
}

void Keyboard::valueChanged(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  // The lift that ends a hold is not a tap.
  if (self->_held) {
    self->_held = false;
    return;
  }
  uint32_t id = lv_buttonmatrix_get_selected_button(self->_kb);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char* text = lv_buttonmatrix_get_button_text(self->_kb, id);
  if (text == nullptr) return;
  self->key(text);
}

// Holding a letter with variants shows them in a strip above the finger; the
// next tap picks one, a tap anywhere else closes it.
void Keyboard::longPressed(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(self->_kb);
  const char* text = id == LV_BUTTONMATRIX_BUTTON_NONE ? nullptr : lv_buttonmatrix_get_button_text(self->_kb, id);
  if (text == nullptr) return;
  bool upper = lv_keyboard_get_mode(self->_kb) == LV_KEYBOARD_MODE_TEXT_UPPER;
  char variants[64];
  if (!touchKeyVariants(touchKeymap(kbdLayoutAt(self->_layout).code), upper, text, variants, sizeof(variants))) return;
  self->_held = true;
  self->showVariants(text, variants);
}

void Keyboard::showVariants(const char* base, const char* variants) {
  closeVariants();
  int n = 0, o = 0;
  _variantKeys[n++] = _variantText;
  o += snprintf(_variantText, sizeof(_variantText), "%s", base) + 1;
  for (const char* p = variants; *p && n < MAX_VARIANTS && o + 5 < (int)sizeof(_variantText);) {
    int len = ((uint8_t)*p >= 0xF0) ? 4 : ((uint8_t)*p >= 0xE0) ? 3 : ((uint8_t)*p >= 0xC0) ? 2 : 1;
    _variantKeys[n++] = _variantText + o;
    memcpy(_variantText + o, p, len);
    _variantText[o + len] = '\0';
    o += len + 1;
    p += len;
  }
  _variantKeys[n] = "";

  _popup = fullScreenLayer(lv_obj_get_screen(_kb));
  lv_obj_add_event_cb(_popup, variantDismiss, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_popup, popupDeleted, LV_EVENT_DELETE, this);

  lv_obj_t* strip = lv_buttonmatrix_create(_popup);
  lv_buttonmatrix_set_map(strip, _variantKeys);
  lv_obj_add_style(strip, theme::style(theme::Style::Card), 0);
  lv_obj_set_style_text_font(strip, keyFont(), LV_PART_ITEMS);
  int w = n * POPUP_KEY;
  int hres = lv_display_get_horizontal_resolution(nullptr);
  if (w > hres - 4) w = hres - 4;
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  int x = p.x - w / 2, maxX = hres - w - 2;
  lv_obj_set_size(strip, w, POPUP_H);
  lv_obj_set_pos(strip, x < 2 ? 2 : x > maxX ? maxX : x, p.y - POPUP_H - 16 < 0 ? 0 : p.y - POPUP_H - 16);
  lv_obj_add_event_cb(strip, variantPicked, LV_EVENT_VALUE_CHANGED, this);
  fadeShow(_popup, true);
}

void Keyboard::closeVariants() {
  if (_popup != nullptr) lv_obj_delete(_popup);
}

void Keyboard::variantPicked(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  lv_obj_t* strip = (lv_obj_t*)lv_event_get_target(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(strip);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  self->type(self->_variantKeys[id]);
  lv_async_call([](void* ctx) { ((Keyboard*)ctx)->closeVariants(); }, self);
}

void Keyboard::variantDismiss(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == self->_popup) self->closeVariants();
}

// The popup lives on the screen and goes with it.
void Keyboard::popupDeleted(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  if (self->_popup == lv_event_get_target(e)) self->_popup = nullptr;
}

void Keyboard::closeLanguages() {
  if (_catcher != nullptr) lv_obj_delete(_catcher);
  _catcher = nullptr;
  lv_dropdown_close(_languages);
}

void Keyboard::languagesDismissed(lv_event_t* e) { ((Keyboard*)lv_event_get_user_data(e))->closeLanguages(); }

void Keyboard::languagePicked(lv_event_t* e) {
  Keyboard* self = (Keyboard*)lv_event_get_user_data(e);
  self->closeLanguages();
  self->setLayout((int)lv_dropdown_get_selected(self->_languages), true);
}

}  // namespace touch
}  // namespace mishmesh

#endif
