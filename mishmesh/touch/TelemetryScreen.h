#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/ContactsService.h>

namespace mishmesh {
namespace touch {

// Asks a contact for its telemetry and lists what comes back.
class TelemetryScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, Nav* nav, const uint8_t* key, const char* name);

private:
  ContactsService* _svc = nullptr;
  uint8_t _key[PUBKEY_LEN] = {};
  lv_obj_t* _list = nullptr;
  lv_obj_t* _empty = nullptr;
  uint32_t _seq = 0;
  uint32_t _askedAt = 0;

  void request();
  void show(const TelemetryView& v);

  void finish(const char* message);
  void tick() override;
  void tapped(int id) override;
};

}  // namespace touch
}  // namespace mishmesh

#endif
