#pragma once

namespace mishmesh {

// On-screen keyboard layouts for the touch UI, one per KeyboardLayouts code:
// three letter rows as typed on that language's own keyboard (Turkish Q,
// QWERTZ, AZERTY, JCUKEN...), lower and upper case, keys separated by spaces.
// Letters that do not fit hang off a base key and come up when it is held:
// "e=<variants> a=<variants>", same case as the page.
struct TouchKeymap {
  const char* code;
  const char* lower[3];
  const char* upper[3];
  const char* lowerVariants;
  const char* upperVariants;
};

// The keymap for a layout code; English for an unknown one.
const TouchKeymap& touchKeymap(const char* code);

// Fills out with what holding key offers (UTF-8 letters back to back, NUL
// terminated); false when the key has none.
bool touchKeyVariants(const TouchKeymap& k, bool upper, const char* key, char* out, int cap);

// How many letters each row of a page gets when a row holds at most maxKeys
// keys: the language's own three rows when they fit (the third also holds
// shift and backspace), else every letter in reading order, spread evenly
// over four. Returns the row count, 3 or 4.
int touchKeyRows(const TouchKeymap& k, bool upper, int maxKeys, int counts[4]);

}  // namespace mishmesh
