#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/ContactLogic.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// Auto-add rules and bulk cleanup, in the shared row order.
class ContactsSettingsScreen {
public:
  lv_obj_t* build(ContactsService* contacts, Nav* nav);

private:
  ContactsService* _svc = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _list = nullptr;
  ContactsSettingsRow _pending = ContactsSettingsRow::RemoveAll;
  const char* _hopRows[12];
  char _hopLabels[12][12];

  void fill();

  static void toggled(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
  static void hopsPicked(void* ctx, int row);
  static void removeConfirmed(void* ctx);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
