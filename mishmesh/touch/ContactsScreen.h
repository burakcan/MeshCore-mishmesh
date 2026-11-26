#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "VirtualList.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactLogic.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Every contact in one list, narrowed by filter chips. Rows read through a
// cached index (ContactFilterCache), so scrolling never scans the table.
class ContactsScreen : private VirtualList::Source {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav);

private:
  enum Filter : uint8_t { All, Favourites, Users, Repeaters, Rooms, Sensors, FILTER_COUNT };

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _empty = nullptr;
  lv_obj_t* _chips[FILTER_COUNT];
  VirtualList _list;
  ContactFilterCache _cache;
  bool _hasSelf = false;
  uint32_t _shownSeq = 0;
  int32_t _selfLat = 0, _selfLon = 0;

  void applyFilter();
  void refresh();

  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  void rowClicked(int index) override;

  static void chipClicked(lv_event_t* e);
  static void changed(lv_observer_t* o, lv_subject_t* s);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void discoverClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
