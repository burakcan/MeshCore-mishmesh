#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactsService.h>

namespace mishmesh {
namespace touch {

// Nodes heard but not added, and (radar in the header) an active scan for
// repeaters and sensors. Tapping one offers to add it.
class DiscoverScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav);

private:
  static const int MAX_ROWS = 40;
  enum Tap { Scan = MAX_ROWS };

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  lv_obj_t* _list = nullptr;
  lv_obj_t* _scan = nullptr;
  lv_obj_t* _empty = nullptr;
  uint32_t _builtSeq = 0;
  int _builtHeard = -1;
  bool _builtScanning = false;
  uint8_t _keys[MAX_ROWS][PUBKEY_LEN];
  uint8_t _pickedKey[PUBKEY_LEN] = {};

  void fill();
  const char* nameFor(const uint8_t* key) const;
  void addRow(const ContactView& v, const char* detail, const char* note, const uint8_t* key, int& n);

  void scan();
  void tick() override;
  void tapped(int id) override;
  static void addPicked(void* ctx, int row);
};

}  // namespace touch
}  // namespace mishmesh

#endif
