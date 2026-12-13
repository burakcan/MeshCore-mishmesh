#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include "VirtualList.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactLogic.h>

namespace mishmesh {
namespace touch {

class ContactPickerScreen : private LiveScreen, private VirtualList::Source {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav, const char* title, ContactKind kind,
                  Nav::ContactFn pick, void* ctx);

private:
  AppServices* _app = nullptr;
  Nav::ContactFn _pick = nullptr;
  void* _ctx = nullptr;
  VirtualList _list;
  ContactFilterCache _cache;

  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  void rowClicked(int index) override;
};

}  // namespace touch
}  // namespace mishmesh

#endif
