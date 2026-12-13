#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>
#include <stdint.h>

namespace mishmesh {
namespace touch {

// A scrolling list where only the rows on screen exist. LVGL walks every
// object on every frame and each one costs pool memory, so a long list keeps
// a small pool of rows, moves them as it scrolls and asks the owner to fill
// them with the item they now show. Unlike LVGL's infinite scrolling example,
// rows are reused rather than created and deleted while scrolling, and the
// item count is known, so the scrollbar is exact.
//
// Rows are equal height unless the source reports per-item heights; those
// lists hold at most MAX_ITEMS items.
class VirtualList {
public:
  static const int MAX_ITEMS = 128;

  struct Source {
    virtual ~Source() {}
    // Builds one empty row inside parent. The list sizes, places and hides it.
    virtual lv_obj_t* makeRow(lv_obj_t* parent) = 0;
    // Shows item index in row; returning false hides the row.
    virtual bool fillRow(lv_obj_t* row, int index) = 0;
    virtual void rowClicked(int index) { (void)index; }
    // A long press; true when it was used, and the tap at its end is not
    // reported.
    virtual bool rowHeld(int index) { (void)index; return false; }
    // Height of item index, or -1 for the list's row height. Called for every
    // item on setCount(), so it should be cached by the source.
    virtual int itemHeight(int index) { (void)index; return -1; }
  };

  // The returned object is the scroll container; size it like any other.
  // rowHeight is the row size, or the smallest one when heights vary: it
  // decides how many rows the pool needs to cover the screen.
  lv_obj_t* create(lv_obj_t* parent, int rowHeight, Source* source);
  void setCount(int count);   // also re-reads heights and refills the visible rows
  void refill();              // the items changed but not their number or size
  int count() const { return _count; }

  // Puts item index at the top, or with alignBottom its bottom at the bottom.
  void scrollToIndex(int index, bool alignBottom, bool anim);
  void scrollToEnd(bool anim);
  bool atBottom() const;
  bool atTop() const;
  void scrollBy(int32_t dy);   // positive moves the view down the list
  // Item shown by a pooled row (or any object inside one), -1 if none.
  int indexOf(lv_obj_t* obj) const;

private:
  static const int MAX_POOL = 16;

  Source* _source = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _spacer = nullptr;
  lv_obj_t* _pool[MAX_POOL];
  int _slotIndex[MAX_POOL];   // item each pooled row shows, -1 when unused
  int _poolSize = 0;
  int _rowHeight = 0;
  int _count = 0;
  bool _variable = false;
  bool _held = false;
  int32_t _offset[MAX_ITEMS + 1];   // top of each item; [count] is the total

  int32_t offsetOf(int index) const;
  int32_t heightOf(int index) const { return offsetOf(index + 1) - offsetOf(index); }
  int indexAt(int32_t y) const;
  void place(bool refill);
  void fill(int slot, int index);

  static void scrolled(lv_event_t* e);
  static void pressed(lv_event_t* e);
  static void held(lv_event_t* e);
  static void clicked(lv_event_t* e);
  static void deleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
