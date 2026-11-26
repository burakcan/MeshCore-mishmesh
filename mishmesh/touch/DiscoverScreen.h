#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactsService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Nodes heard but not added, and (radar in the header) an active scan for
// repeaters and sensors. Tapping one offers to add it.
class DiscoverScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav);

private:
  static const int MAX_ROWS = 40;

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _scan = nullptr;
  lv_timer_t* _tick = nullptr;
  uint32_t _builtSeq = 0;
  int _builtHeard = -1;
  bool _builtScanning = false;
  uint8_t _keys[MAX_ROWS][PUBKEY_LEN];
  uint8_t _pickedKey[PUBKEY_LEN] = {};

  void fill();
  const char* nameFor(const uint8_t* key) const;
  void addRow(const char* title, const char* detail, const uint8_t* key, int& n);

  static void scanClicked(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
  static void addPicked(void* ctx, int row);
  static void tick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
