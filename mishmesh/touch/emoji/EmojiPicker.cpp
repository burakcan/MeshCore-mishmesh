#ifdef MISHMESH_TOUCH_UI

#include "EmojiPicker.h"
#include "EmojiData.h"
#include "../Theme.h"
#include "../Keyboard.h"
#include "../Ui.h"
#include <string.h>

namespace mishmesh {
namespace touch {

static const int TAB_H = 30;
static const int ROW_H = 30;

// Rows never straddle a group, so a tab can scroll to its first row.
static uint16_t s_rowStart[EmojiPicker::MAX_ROWS];
static uint8_t s_rowLen[EmojiPicker::MAX_ROWS];
static uint16_t s_groupRow[EMOJI_GROUPS];
static int s_rows = 0;

// Shared by every picker: what was picked lately, newest first.
static const char* s_recent[EmojiPicker::RECENT];
static int s_recentCount = 0;

static const char* const TABS[] = {
  "ABC", "\xF0\x9F\x95\x92", "\xF0\x9F\x98\x80", "\xF0\x9F\x91\x8B", "\xF0\x9F\x90\xB6", "\xF0\x9F\x8D\x8E",
  "\xF0\x9F\x9A\x97", "\xE2\x9A\xBD", "\xF0\x9F\x92\xA1", "\xE2\x9D\xA4", ""};
// Tab 1 is recents; tabs 2.. are the groups in order.
static const int TAB_RECENT = 1;

void EmojiPicker::build() {
  if (s_rows > 0) return;
  for (int g = 0; g < EMOJI_GROUPS; g++) {
    int from = EMOJI_GROUP_START[g];
    int to = g + 1 < EMOJI_GROUPS ? EMOJI_GROUP_START[g + 1] : EMOJI_PICK_COUNT;
    s_groupRow[g] = (uint16_t)s_rows;
    for (int i = from; i < to && s_rows < MAX_ROWS; i += PER_ROW) {
      s_rowStart[s_rows] = (uint16_t)i;
      s_rowLen[s_rows] = (uint8_t)(to - i < PER_ROW ? to - i : PER_ROW);
      s_rows++;
    }
  }
}

int EmojiPicker::recentRows() const { return (s_recentCount + PER_ROW - 1) / PER_ROW; }

bool EmojiPicker::rowRange(int row, const char* const** first, int* n) const {
  int r = recentRows();
  if (row < r) {
    *first = s_recent + row * PER_ROW;
    *n = s_recentCount - row * PER_ROW < PER_ROW ? s_recentCount - row * PER_ROW : PER_ROW;
    return true;
  }
  row -= r;
  if (row >= s_rows) return false;
  *first = EMOJI_PICK + s_rowStart[row];
  *n = s_rowLen[row];
  return true;
}

lv_obj_t* EmojiPicker::create(lv_obj_t* parent, lv_obj_t* textarea, DoneFn done, void* ctx) {
  build();
  _ta = textarea;
  _done = done;
  _ctx = ctx;
  _root = box(parent);
  lv_obj_set_flex_flow(_root, LV_FLEX_FLOW_COLUMN);

  lv_obj_t* tabs = lv_buttonmatrix_create(_root);
  lv_buttonmatrix_set_map(tabs, TABS);
  lv_obj_set_size(tabs, LV_PCT(100), TAB_H);
  lv_obj_add_event_cb(tabs, tabPicked, LV_EVENT_VALUE_CHANGED, this);

  lv_obj_t* list = _list.create(_root, ROW_H, this);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  _list.setCount(recentRows() + s_rows);
  return _root;
}

// Picks are CLICKED, which LVGL skips after a scroll; the matrix's own
// VALUE_CHANGED fires on touch-down and would type on every drag.
lv_obj_t* EmojiPicker::makeRow(lv_obj_t* parent) {
  lv_obj_t* row = lv_buttonmatrix_create(parent);
  lv_obj_add_event_cb(row, picked, LV_EVENT_CLICKED, this);
  return row;
}

// A short last row keeps full-width keys from stretching: it is padded with
// hidden keys.
bool EmojiPicker::fillRow(lv_obj_t* row, int index) {
  const char* const* first;
  int n;
  if (!rowRange(index, &first, &n)) return false;
  int slot = (int)(intptr_t)lv_obj_get_user_data(row);
  if (slot < 0 || slot >= POOL) return false;
  const char** map = _rowMap[slot];
  for (int i = 0; i < PER_ROW; i++) map[i] = i < n ? first[i] : " ";
  map[PER_ROW] = "";
  lv_buttonmatrix_set_map(row, map);
  // A map of the same size keeps the old flags.
  lv_buttonmatrix_clear_button_ctrl_all(row, LV_BUTTONMATRIX_CTRL_HIDDEN);
  for (int i = n; i < PER_ROW; i++) lv_buttonmatrix_set_button_ctrl(row, i, LV_BUTTONMATRIX_CTRL_HIDDEN);
  return true;
}

// The emoji is read off the key as drawn, so a row filled before the
// recents changed still types what it shows. A sequence that does not fit
// whole is not typed at all: half of one changes its meaning.
void EmojiPicker::picked(lv_event_t* e) {
  EmojiPicker* self = (EmojiPicker*)lv_event_get_user_data(e);
  lv_obj_t* row = (lv_obj_t*)lv_event_get_current_target(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(row);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE || id >= (uint32_t)PER_ROW) return;
  if (lv_buttonmatrix_has_button_ctrl(row, id, LV_BUTTONMATRIX_CTRL_HIDDEN)) return;
  const char* emoji = lv_buttonmatrix_get_button_text(row, id);
  if (emoji == nullptr || emoji[0] == ' ') return;
  int room = textRoom(self->_ta);
  if (room >= 0 && (int)strlen(emoji) > room) return;
  lv_textarea_add_text(self->_ta, emoji);
  int rowsBefore = self->recentRows();
  int at = 0;
  while (at < s_recentCount && s_recent[at] != emoji) at++;
  if (at == s_recentCount && s_recentCount < RECENT) s_recentCount++;
  if (at >= RECENT) at = RECENT - 1;
  memmove(s_recent + 1, s_recent, at * sizeof(s_recent[0]));
  s_recent[0] = emoji;
  self->_list.setCount(self->recentRows() + s_rows);
  // A new recents row above would push the grid down under the finger.
  if (self->recentRows() > rowsBefore && !self->_list.atTop()) self->_list.scrollBy(ROW_H);
}

void EmojiPicker::shown() { _list.setCount(recentRows() + s_rows); }

void EmojiPicker::tabPicked(lv_event_t* e) {
  EmojiPicker* self = (EmojiPicker*)lv_event_get_user_data(e);
  uint32_t id = lv_buttonmatrix_get_selected_button((lv_obj_t*)lv_event_get_target(e));
  if (id > (uint32_t)(TAB_RECENT + EMOJI_GROUPS)) return;
  if (id == 0) {
    if (self->_done) self->_done(self->_ctx);
    return;
  }
  // Recents may have grown since the list was sized.
  self->_list.setCount(self->recentRows() + s_rows);
  int row = id == (uint32_t)TAB_RECENT ? 0 : self->recentRows() + s_groupRow[id - TAB_RECENT - 1];
  self->_list.scrollToIndex(row, false, true);
}

}  // namespace touch
}  // namespace mishmesh

#endif
