#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

// One contact: who and where it is, then what can be done with it, in the
// shared order (ContactActions). Favorite is the header star; telemetry
// permissions are switches here rather than a screen of their own.
class ContactDetailScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav, const uint8_t* key);

private:
  enum Tap { Star = -1 };   // the rest are ContactActions

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  uint8_t _key[PUBKEY_LEN] = {};
  char _name[33] = {0};
  uint8_t _type = 0;
  bool _favourite = false;
  bool _found = false;
  lv_obj_t* _star = nullptr;
  lv_obj_t* _path = nullptr;
  lv_obj_t* _ping = nullptr;
  uint32_t _pingSeq = 0;
  uint32_t _pingAt = 0;
  uint8_t _hashSize = 1;
  char _pathHex[63 * 3];

  bool load(ContactView& v);
  void showPath();
  void ping();
  void toggleStar();
  void tick() override;
  void tapped(int id) override;

  static void permToggled(lv_event_t* e);
  static bool renamed(void* ctx, const char* text);
  static void hashPicked(void* ctx, int row);
  static bool pathEntered(void* ctx, const char* text);
  static void clearConfirmed(void* ctx);
  static void deleteConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
