#ifdef MISHMESH_TOUCH_UI

#include "VirtualList.h"
#include "ScrollShift.h"
#include "Theme.h"
#include "Ui.h"
#include <stdint.h>

namespace mishmesh {
namespace touch {

lv_obj_t* VirtualList::create(lv_obj_t* parent, int rowHeight, Source* source) {
  _source = source;
  _rowHeight = rowHeight;
  _count = 0;
  _variable = false;

  _list = box(parent);
  // Clickable so a drag that starts on empty space below the rows scrolls.
  lv_obj_add_flag(_list, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(_list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(_list, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_add_event_cb(_list, scrolled, LV_EVENT_SCROLL, this);
  shiftOnScroll(_list);
  lv_obj_add_event_cb(_list, deleted, LV_EVENT_DELETE, this);
  // Gives the container the full list height; the rows only cover the screen.
  _spacer = box(_list);
  lv_obj_set_size(_spacer, 1, 0);

  // One more row than fits, plus one partly shown at each end. Sized for the
  // longer side so the pool still covers the list after a turn to portrait.
  int32_t span = lv_display_get_vertical_resolution(nullptr);
  if (lv_display_get_horizontal_resolution(nullptr) > span) span = lv_display_get_horizontal_resolution(nullptr);
  _poolSize = span / rowHeight + 2;
  if (_poolSize > MAX_POOL) _poolSize = MAX_POOL;
  for (int k = 0; k < _poolSize; k++) {
    lv_obj_t* row = source->makeRow(_list);
    lv_obj_set_size(row, LV_PCT(100), rowHeight);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_user_data(row, (void*)(intptr_t)k);
    lv_obj_add_event_cb(row, pressed, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(row, held, LV_EVENT_LONG_PRESSED, this);
    lv_obj_add_event_cb(row, clicked, LV_EVENT_CLICKED, this);
    _pool[k] = row;
    _slotIndex[k] = -1;
  }
  return _list;
}

void VirtualList::setCount(int count) {
  if (_list == nullptr) return;
  _count = count < 0 ? 0 : count;
  _variable = _count > 0 && _source->itemHeight(0) >= 0;
  if (_variable) {
    if (_count > MAX_ITEMS) _count = MAX_ITEMS;
    _offset[0] = 0;
    for (int i = 0; i < _count; i++) {
      int h = _source->itemHeight(i);
      _offset[i + 1] = _offset[i] + (h >= 0 ? h : _rowHeight);
    }
  }
  lv_obj_set_height(_spacer, offsetOf(_count));
  place(true);
}

int32_t VirtualList::offsetOf(int index) const {
  return _variable ? _offset[index] : (int32_t)index * _rowHeight;
}

// The last item whose top is at or above y.
int VirtualList::indexAt(int32_t y) const {
  if (!_variable) return y / _rowHeight;
  int lo = 0, hi = _count;
  while (hi - lo > 1) {
    int mid = (lo + hi) / 2;
    if (_offset[mid] <= y) lo = mid;
    else hi = mid;
  }
  return lo;
}

void VirtualList::scrollToIndex(int index, bool alignBottom, bool anim) {
  if (_list == nullptr || _count == 0) return;
  if (index < 0) index = 0;
  if (index >= _count) index = _count - 1;
  lv_obj_update_layout(_list);
  int32_t y = alignBottom ? offsetOf(index + 1) - lv_obj_get_content_height(_list) : offsetOf(index);
  if (y < 0) y = 0;
  lv_obj_scroll_to_y(_list, y, anim ? LV_ANIM_ON : LV_ANIM_OFF);
  if (!anim) place(false);
}

void VirtualList::scrollToEnd(bool anim) { scrollToIndex(_count - 1, true, anim); }

bool VirtualList::atTop() const { return _list == nullptr || lv_obj_get_scroll_y(_list) <= 0; }

bool VirtualList::atBottom() const {
  return _list == nullptr || lv_obj_get_scroll_bottom(_list) <= 2;
}

void VirtualList::scrollBy(int32_t dy) {
  if (_list == nullptr) return;
  lv_obj_scroll_by(_list, 0, -dy, LV_ANIM_OFF);
  place(false);
}

void VirtualList::refill() {
  if (_list != nullptr) place(true);
}

void VirtualList::fill(int slot, int index) {
  lv_obj_t* row = _pool[slot];
  if (!_source->fillRow(row, index)) {
    lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
    _slotIndex[slot] = -1;
    return;
  }
  _slotIndex[slot] = index;
  lv_obj_set_y(row, offsetOf(index));
  if (_variable) lv_obj_set_height(row, heightOf(index));
  lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
}

// Item i always lives in slot i % pool size, so scrolling by one row refills
// one row instead of all of them.
void VirtualList::place(bool refill) {
  int first = indexAt(lv_obj_get_scroll_y(_list));
  if (first < 0) first = 0;
  // The pool is sized for the longer side; fill only what the list's own
  // height needs (display height until it is laid out).
  int viewH = lv_obj_get_content_height(_list);
  if (viewH <= 0) viewH = lv_display_get_vertical_resolution(nullptr);
  int need = viewH / _rowHeight + 2;
  if (need > _poolSize) need = _poolSize;
  for (int index = first; index < first + _poolSize; index++) {
    int slot = index % _poolSize;
    if (index >= _count) {
      lv_obj_add_flag(_pool[slot], LV_OBJ_FLAG_HIDDEN);
      _slotIndex[slot] = -1;
    } else if (index >= first + need) {
      if (_slotIndex[slot] >= 0) {
        lv_obj_add_flag(_pool[slot], LV_OBJ_FLAG_HIDDEN);
        _slotIndex[slot] = -1;
      }
    } else if (refill || _slotIndex[slot] != index) {
      fill(slot, index);
    }
  }
}

int VirtualList::indexOf(lv_obj_t* obj) const {
  while (obj != nullptr && lv_obj_get_parent(obj) != _list) obj = lv_obj_get_parent(obj);
  if (obj == nullptr) return -1;
  int slot = (int)(intptr_t)lv_obj_get_user_data(obj);
  return slot >= 0 && slot < _poolSize && _pool[slot] == obj ? _slotIndex[slot] : -1;
}

void VirtualList::scrolled(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  if (self->_list == lv_event_get_target(e)) self->place(false);
}

void VirtualList::pressed(lv_event_t* e) { ((VirtualList*)lv_event_get_user_data(e))->_held = false; }

void VirtualList::held(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  int index = self->indexOf((lv_obj_t*)lv_event_get_current_target(e));
  if (index >= 0) self->_held = self->_source->rowHeld(index);
}

void VirtualList::clicked(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  lv_obj_t* row = (lv_obj_t*)lv_event_get_target(e);
  // Rows of an older list still sliding out map through this list's slots.
  if (self->_held || lv_obj_get_parent(row) != self->_list) return;
  int slot = (int)(intptr_t)lv_obj_get_user_data(row);
  if (slot >= 0 && slot < self->_poolSize && self->_slotIndex[slot] >= 0)
    self->_source->rowClicked(self->_slotIndex[slot]);
}

void VirtualList::deleted(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  // A newer list may already be built while this one's screen slides out.
  if (self->_list == lv_event_get_target(e)) self->_list = nullptr;
}

}  // namespace touch
}  // namespace mishmesh

#endif
