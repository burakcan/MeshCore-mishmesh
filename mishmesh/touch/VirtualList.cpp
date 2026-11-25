#ifdef MISHMESH_TOUCH_UI

#include "VirtualList.h"
#include "Theme.h"
#include "Ui.h"
#include <stdint.h>

namespace mishmesh {
namespace touch {

lv_obj_t* VirtualList::create(lv_obj_t* parent, int rowHeight, Source* source) {
  _source = source;
  _rowHeight = rowHeight;
  _count = 0;

  _list = box(parent);
  lv_obj_add_flag(_list, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(_list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(_list, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_add_event_cb(_list, scrolled, LV_EVENT_SCROLL, this);
  lv_obj_add_event_cb(_list, deleted, LV_EVENT_DELETE, this);
  // Gives the container the full list height; the rows only cover the screen.
  _spacer = box(_list);
  lv_obj_set_size(_spacer, 1, 0);

  // One more row than fits, plus one partly shown at each end.
  _poolSize = lv_display_get_vertical_resolution(nullptr) / rowHeight + 2;
  if (_poolSize > MAX_POOL) _poolSize = MAX_POOL;
  for (int k = 0; k < _poolSize; k++) {
    lv_obj_t* row = source->makeRow(_list);
    lv_obj_set_size(row, LV_PCT(100), rowHeight);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_user_data(row, (void*)(intptr_t)k);
    lv_obj_add_event_cb(row, clicked, LV_EVENT_CLICKED, this);
    _pool[k] = row;
    _slotIndex[k] = -1;
  }
  return _list;
}

void VirtualList::setCount(int count) {
  if (_list == nullptr) return;
  _count = count < 0 ? 0 : count;
  lv_obj_set_height(_spacer, _count * _rowHeight);
  place(true);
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
  lv_obj_set_y(row, index * _rowHeight);
  lv_obj_remove_flag(row, LV_OBJ_FLAG_HIDDEN);
}

// Item i always lives in slot i % pool size, so scrolling by one row refills
// one row instead of all of them.
void VirtualList::place(bool refill) {
  int first = lv_obj_get_scroll_y(_list) / _rowHeight;
  if (first < 0) first = 0;
  for (int index = first; index < first + _poolSize; index++) {
    int slot = index % _poolSize;
    if (index >= _count) {
      lv_obj_add_flag(_pool[slot], LV_OBJ_FLAG_HIDDEN);
      _slotIndex[slot] = -1;
    } else if (refill || _slotIndex[slot] != index) {
      fill(slot, index);
    }
  }
}

void VirtualList::scrolled(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  if (self->_list == lv_event_get_target(e)) self->place(false);
}

void VirtualList::clicked(lv_event_t* e) {
  VirtualList* self = (VirtualList*)lv_event_get_user_data(e);
  int slot = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_target(e));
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
