#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/RemoteCommand.h>

namespace mishmesh {
namespace touch {

// Everything a logged-in repeater offers: its status, the command line, the
// shared catalog's sections and the one-shot actions.
class RepeaterScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppServices* app, Nav* nav, const uint8_t* key);

private:
  // Catalog sections use their index as the row id.
  enum Tap { Status = -5, Console, SendAdvert, SyncClock, Reboot };

  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  uint8_t _pub[PUBKEY_LEN] = {};
  RemoteCommand _cmd;
  const char* _done = "";

  void run(const char* cmd, const char* done);
  void tick() override;
  void tapped(int id) override;
  static void rebootConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
