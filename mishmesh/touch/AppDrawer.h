#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "AppCatalog.h"
#include "PullSheet.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The app launcher: a sheet that comes up from the bottom edge to just under
// the status bar, holding an icon for every app the touch UI can open. Swipe
// up on Home (or tap the grid button) to bring it out; drag it down or press
// Back to put it away. Built once on the top layer; quick settings stays shut
// while it is out.
class AppDrawer : private PullSheet::Host {
public:
  struct Host {
    virtual ~Host() {}
    // Open: the scrim joins the Back key group; closed: it has left.
    virtual void appDrawerOpened(lv_obj_t* scrim) = 0;
    virtual void appDrawerClosed() = 0;
    // On every move; offset 0 is shut.
    virtual void appDrawerMoved(int32_t offset, int32_t height) = 0;
    virtual void launchApp(apps::App a) = 0;
  };

  void begin(Host* host);
  void pullFrom(lv_obj_t* obj) { _sheet.pullFrom(obj); }
  void open() { _sheet.open(); }
  // No animation. A launch hands Back to the app while the sheet is still
  // out, so the host is told again even when the sheet was never shut.
  void openNow();
  void closeNow() { _sheet.closeNow(); }   // no animation
  bool dragged() const { return _sheet.dragged(); }
  // Screens load under the top layer, so for an app to slide over the
  // launcher, or off it, the drawer rides on Home as it is until scr has
  // finished coming or going. shutAfter: it was a launch, so it rides until
  // scr goes and then goes back shut.
  void lendTo(lv_obj_t* scr, bool shutAfter);
  bool lent() const;
  // Ends a lend that no transition picked up: back on the top layer, open.
  void takeBack();

private:
  static const int MAX_ROWS = 3;

  Host* _host = nullptr;
  PullSheet _sheet;
  lv_obj_t* _holder = nullptr;   // scrim and panel, so they move as one
  lv_obj_t* _panel = nullptr;
  lv_obj_t* _fill = nullptr;
  lv_obj_t* _grid = nullptr;
  bool _shutAfter = false;
  // LVGL keeps the pointer: the row template has to outlive the grid.
  int32_t _rows[MAX_ROWS + 1];

  void arrange();
  void giveBack();
  void sheetOpened(PullSheet* s, lv_obj_t* scrim) override;
  void sheetClosed(PullSheet* s) override;

  static void moved(void* ctx, int32_t offset, int32_t height);
  static void iconClicked(lv_event_t* e);
  static void transitionDone(lv_event_t* e);
  static void unreadChanged(lv_observer_t* o, lv_subject_t* s);
  static void layerResized(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
