#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Keyboard.h"
#include "LiveScreen.h"
#include "Theme.h"
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/ServerLogin.h>

namespace mishmesh {
namespace touch {

// The password for a room or repeater, then the wait for its answer. With a
// remembered password it opens on the wait.
class LoginScreen : private LiveScreen {
public:
  lv_obj_t* build(ContactsService* contacts, AppletStorage* storage, Nav* nav, const ContactView& server);

private:
  AppletStorage* _storage = nullptr;
  uint8_t _pub[PUBKEY_LEN] = {};
  char _name[33] = {};
  bool _room = false;
  bool _save = false;
  ServerLogin _login;
  Keyboard _keyboard;
  lv_obj_t* _form = nullptr;
  lv_obj_t* _field = nullptr;
  lv_obj_t* _chip = nullptr;
  lv_obj_t* _wait = nullptr;
  lv_obj_t* _ok = nullptr;

  enum Tap { Submit, Save };

  void showForm(const char* error);
  void setTitle(const char* text, theme::Token color);
  void showWait();
  void submit();
  void finish();
  void tick() override;
  void tapped(int id) override;
};

}  // namespace touch
}  // namespace mishmesh

#endif
