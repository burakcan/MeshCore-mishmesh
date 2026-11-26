#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactLogic.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// One contact: who and where it is, then what can be done with it, in the
// shared order (ContactActions). Favorite is the header star; telemetry
// permissions are switches here rather than a screen of their own.
class ContactDetailScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav, const uint8_t* key);

private:
  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  uint8_t _key[PUBKEY_LEN] = {};
  char _name[33] = {0};
  uint8_t _type = 0;
  bool _favourite = false;
  bool _found = false;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _star = nullptr;
  lv_obj_t* _path = nullptr;
  lv_obj_t* _ping = nullptr;
  lv_timer_t* _poll = nullptr;
  uint32_t _pingSeq = 0;
  uint32_t _pingAt = 0;
  uint8_t _hashSize = 1;
  char _pathHex[63 * 3];

  bool load();
  void infoRow(lv_obj_t* list, const char* label, const char* value);
  void showPath();

  static void backClicked(lv_event_t* e);
  static void starClicked(lv_event_t* e);
  static void actionClicked(lv_event_t* e);
  static void permToggled(lv_event_t* e);
  static void pollTick(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static bool renamed(void* ctx, const char* text);
  static void hashPicked(void* ctx, int row);
  static bool pathEntered(void* ctx, const char* text);
  static void clearConfirmed(void* ctx);
  static void deleteConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
