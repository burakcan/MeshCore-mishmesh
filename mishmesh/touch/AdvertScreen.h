#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactsService.h>

namespace mishmesh {
namespace touch {

// Sends this node's advert, near or across the mesh, over a list of the
// adverts heard from others.
class AdvertScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav);

private:
  enum Tap { ZeroHop = -3, Flood, Settings };   // below the list's row numbers
  static const int MAX_ROWS = 16;

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _empty = nullptr;
  uint8_t _keys[MAX_ROWS][PUBKEY_LEN];
  uint8_t _pickedKey[PUBKEY_LEN] = {};
  uint32_t _shown = 0;

  void fill();
  uint32_t fingerprint() const;
  void tick() override;
  void tapped(int id) override;
  static void addPicked(void* ctx, int row);
};

}  // namespace touch
}  // namespace mishmesh

#endif
