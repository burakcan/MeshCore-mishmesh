#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "../VirtualList.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The emoji grid that stands in for the keyboard: group tabs over a scrolling
// list of rows, recently used first. A pick goes into the text area as typed
// text, so the byte limit applies to it.
class EmojiPicker : private VirtualList::Source {
public:
  typedef void (*DoneFn)(void* ctx);

  // done runs when the ABC tab asks for the keyboard back.
  lv_obj_t* create(lv_obj_t* parent, lv_obj_t* textarea, DoneFn done, void* ctx);
  void shown();   // recents may have changed since it was last open

  static const int MAX_ROWS = 200;
  static const int RECENT = 16;

private:
  static const int PER_ROW = 8;
  static const int POOL = 16;   // VirtualList's largest pool

  lv_obj_t* _root = nullptr;
  lv_obj_t* _ta = nullptr;
  DoneFn _done = nullptr;
  void* _ctx = nullptr;
  VirtualList _list;
  const char* _rowMap[POOL][PER_ROW + 1];

  void build();
  int recentRows() const;
  bool rowRange(int row, const char* const** first, int* n) const;

  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;

  static void picked(lv_event_t* e);
  static void tabPicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
