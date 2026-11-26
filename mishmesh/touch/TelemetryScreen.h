#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/ContactsService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Asks a contact for its telemetry and lists what comes back.
class TelemetryScreen {
public:
  lv_obj_t* build(ContactsService* contacts, Nav* nav, const uint8_t* key, const char* name);

private:
  ContactsService* _svc = nullptr;
  Nav* _nav = nullptr;
  uint8_t _key[PUBKEY_LEN] = {};
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _status = nullptr;
  lv_timer_t* _poll = nullptr;
  uint32_t _seq = 0;
  uint32_t _askedAt = 0;

  void request();
  void show(const TelemetryView& v);

  static void pollTick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void againClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
