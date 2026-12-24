#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// What shows over any screen: a dialog, a sheet of choices, the banner for a
// new message and the toast. At most one of each. Back closes them one at a
// time, in the order top() gives.
class Overlays {
public:
  struct Host {
    virtual ~Host() {}
    // One opened or closed: Back may belong to something else now.
    virtual void overlaysChanged() = 0;
    virtual void dialogClosed() = 0;
    virtual void bannerTapped(const ConvoKey& k) = 0;
  };

  void begin(lv_group_t* keys, Host* host);
  lv_obj_t* top() const { return _dialog ? _dialog : _sheet ? _sheet : _banner; }
  // A sheet or a confirm belongs to the screen it was opened on. Alerts, the
  // banner and the toast stay up across screens.
  void leaveScreen();
  void resized();

  void alert(const char* title, const char* body) { showDialog(title, body, nullptr); }
  void confirm(const char* title, const char* body, const char* action, Nav::ConfirmFn fn, void* ctx);
  void closeDialog();
  void openSheet(const char* const* rows, int n, Nav::PickFn pick, void* ctx, int checked);
  void showBanner(const ConvoKey& k, const char* name, const char* preview);
  void closeBanner();
  void toast(const char* text);

private:
  lv_group_t* _keys = nullptr;
  Host* _host = nullptr;
  lv_obj_t* _dialog = nullptr;
  bool _confirming = false;
  Nav::ConfirmFn _confirmFn = nullptr;
  void* _confirmCtx = nullptr;
  lv_obj_t* _sheet = nullptr;
  Nav::PickFn _pick = nullptr;
  void* _pickCtx = nullptr;
  lv_obj_t* _banner = nullptr;
  ConvoKey _bannerKey = {};
  lv_obj_t* _toast = nullptr;

  void showDialog(const char* title, const char* body, const char* action);
  void closeSheet();
  void takeKeys(lv_obj_t* obj);
  void dropKeys(lv_obj_t* obj);

  static void dialogDismiss(lv_event_t* e);
  static void confirmClicked(lv_event_t* e);
  static void sheetRowClicked(lv_event_t* e);
  static void sheetDismiss(lv_event_t* e);
  static void sheetDeleted(lv_event_t* e);
  static void bannerClicked(lv_event_t* e);
  static void bannerBack(lv_event_t* e);
  static void bannerDeleted(lv_event_t* e);
  static void toastDeleted(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
