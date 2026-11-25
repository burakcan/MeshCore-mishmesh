#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {

// A scrolling list of equal-height rows where only the rows on screen exist.
// LVGL walks every object on every frame and each one costs pool memory, so a
// long list keeps a small pool of rows, moves them as it scrolls and asks the
// owner to fill them with the item they now show. Unlike LVGL's infinite
// scrolling example, rows are reused rather than created and deleted while
// scrolling, and the item count is known, so the scrollbar is exact.
class VirtualList {
public:
  struct Source {
    virtual ~Source() {}
    // Builds one empty row inside parent. The list sizes, places and hides it.
    virtual lv_obj_t* makeRow(lv_obj_t* parent) = 0;
    // Shows item index in row; returning false hides the row.
    virtual bool fillRow(lv_obj_t* row, int index) = 0;
    virtual void rowClicked(int index) { (void)index; }
  };

  // The returned object is the scroll container; size it like any other.
  lv_obj_t* create(lv_obj_t* parent, int rowHeight, Source* source);
  void setCount(int count);   // also refills the visible rows
  void refill();              // the items changed but not their number
  int count() const { return _count; }

private:
  static const int MAX_POOL = 12;

  Source* _source = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _spacer = nullptr;
  lv_obj_t* _pool[MAX_POOL];
  int _slotIndex[MAX_POOL];   // item each pooled row shows, -1 when unused
  int _poolSize = 0;
  int _rowHeight = 0;
  int _count = 0;

  void place(bool refill);
  void fill(int slot, int index);

  static void scrolled(lv_event_t* e);
  static void clicked(lv_event_t* e);
  static void deleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
