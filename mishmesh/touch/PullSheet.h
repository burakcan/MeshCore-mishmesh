#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/core/PullMath.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// A panel on the top layer that follows the finger out from one screen edge
// and snaps open or shut on release, over a scrim that darkens as it comes.
// One sheet out at a time: while one is pulling or out the others will not
// start, and a press stays with the sheet that took it until the finger lifts.
class PullSheet {
public:
  struct Host {
    virtual ~Host() {}
    // Told once when the sheet snaps toward open or is opened at once, and
    // once when it is gone, however it closes. A pull alone tells nothing.
    virtual void sheetOpened(PullSheet* s, lv_obj_t* scrim) = 0;
    virtual void sheetClosed(PullSheet* s) = 0;
  };
  typedef void (*OffsetFn)(void* ctx, int32_t offset, int32_t height);
  static const lv_opa_t SCRIM_OPA = LV_OPA_60;   // fully out

  // panel is built, on the top layer or in a full-screen holder there; the
  // scrim goes beside it. inset keeps the open sheet that far from the
  // opposite edge by capping the panel's height; 0 leaves the height to the
  // panel. onOffset runs on every move, offset 0 being shut.
  void begin(pull::Edge edge, lv_obj_t* panel, int32_t inset, Host* host, OffsetFn onOffset = nullptr,
             void* ctx = nullptr);
  // A press anywhere on obj can pull the sheet (status bar, Home).
  void pullFrom(lv_obj_t* obj);
  // A control on the panel that keeps its own flags but lets its press
  // become a pull.
  void feed(lv_obj_t* obj);
  void open() { snap(true); }
  // No animation: coming back to it. False when another sheet is out.
  bool openNow();
  void closeNow();   // no animation: the screen is going off
  // The current or last press became a pull; a tap handler checks it.
  bool dragged() const { return _dragged; }
  void relayout();
  lv_obj_t* scrim() const { return _scrim; }

private:
  static pull::PressOwner _owner;
  static PullSheet* _out;   // pulling, out, or on its way back in

  pull::Edge _edge = pull::Edge::Top;
  Host* _host = nullptr;
  OffsetFn _onOffset = nullptr;
  void* _ctx = nullptr;
  lv_obj_t* _panel = nullptr;
  lv_obj_t* _scrim = nullptr;
  int32_t _inset = 0;
  int32_t _height = 0;
  int32_t _offset = 0;
  bool _open = false;   // where the last snap was headed
  int32_t _pressY = 0;
  int32_t _pressOffset = 0;
  bool _dragging = false;
  bool _dragged = false;
  bool _shown = false;
  bool _announced = false;

  void setOffset(int32_t offset);
  void snap(bool open);
  void announce();
  void settle();
  void resized(int32_t h);
  void capHeight();

  static void dragEvent(lv_event_t* e);
  static void scrimClicked(lv_event_t* e);
  static void cancel(lv_event_t* e);
  static void layerResized(lv_event_t* e);
  static void panelResized(lv_event_t* e);
  static void animOffset(void* sheet, int32_t offset);
  static void animDone(lv_anim_t* a);
};

}  // namespace touch
}  // namespace mishmesh

#endif
