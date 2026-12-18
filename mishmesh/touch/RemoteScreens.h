#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include "RadioChoices.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/RemoteAcl.h>
#include <mishmesh/core/RemoteCatalog.h>
#include <mishmesh/core/RemoteCommand.h>
#include <mishmesh/core/RemoteRadio.h>
#include <mishmesh/core/RemoteRegions.h>

namespace mishmesh {
namespace touch {

// A page of a logged-in repeater. begin() asks it for the page's data once;
// build() can then run again on every return from a text entry or picker
// without asking twice.
class RemoteScreen : protected LiveScreen {
public:
  void begin(ContactsService* contacts, AppServices* app, const uint8_t* key);

protected:
  ContactsService* _svc = nullptr;
  AppServices* _app = nullptr;
  uint8_t _pub[PUBKEY_LEN] = {};
  lv_obj_t* _list = nullptr;
  lv_obj_t* _empty = nullptr;

  virtual void request() = 0;
  lv_obj_t* openPage(Nav* nav, const char* title, theme::Icon emptyIcon);
};

class RemoteStatusScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  uint32_t _seq = 0;
  uint32_t _askedAt = 0;
  bool _waiting = false;

  void request() override;
  void fill(const RepeaterStatusView& v);
  void tick() override;
  void tapped(int id) override;
};

// A terminal: what was sent and what came back, and a field to type into.
class RemoteConsoleScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  static const int LOG_CAP = 2048;
  static const int COMMAND_MAX = 120;

  char _log[LOG_CAP] = {};
  RemoteCommand _cmd;
  lv_obj_t* _text = nullptr;

  void request() override;
  void append(const char* prefix, const char* line);
  void show();
  void tick() override;
  void tapped(int id) override;
  static bool entered(void* ctx, const char* text);
};

// One of the catalog's field sections. Each edit is written as it is made.
class RemoteFieldsScreen : public RemoteScreen {
public:
  void setSection(int section) { _section = section; }
  lv_obj_t* build(Nav* nav);

private:
  int _section = 0;
  RemoteSettingsEngine _engine;
  char _values[REMOTE_FIELDS_MAX][REMOTE_VALUE_CAP] = {};
  bool _dirty[REMOTE_FIELDS_MAX] = {};
  bool _fetched[REMOTE_FIELDS_MAX] = {};
  int _editing = 0;
  RemoteSettingsEngine::Phase _shown = RemoteSettingsEngine::Phase::Idle;

  void request() override;
  void fill();
  void store(int field, const char* value);
  void tick() override;
  void tapped(int id) override;
  static bool entered(void* ctx, const char* text);
};

class RemoteRadioScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  static const int FIELDS = (int)RadioField::Tx + 1;
  enum Tap { Save = FIELDS, Again };

  RemoteRadio _radio;
  RadioChoices _choices;
  RadioField _picking = RadioField::Preset;
  RemoteRadio::Phase _shown = RemoteRadio::Phase::Loading;
  lv_obj_t* _save = nullptr;
  char _typed[16] = {};

  void request() override;
  void fill();
  void tick() override;
  void tapped(int id) override;
  static void picked(void* ctx, int row);
  static bool freqDone(void* ctx, const char* text);
  static bool txDone(void* ctx, const char* text);
  static void rebootConfirmed(void* ctx);
};

class RemoteAclScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  enum Tap { Add = MAX_ACL };

  RemoteAcl _acl;
  uint8_t _user[6] = {};
  RemoteAcl::Phase _shown = RemoteAcl::Phase::Loading;

  void request() override;
  void fill();
  void pickLevel(int current);
  void tick() override;
  void tapped(int id) override;
  static void levelPicked(void* ctx, int row);
  static void userPicked(void* ctx, const ContactView& v);
};

class RemoteRegionsScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  enum Tap { Add = RemoteRegions::MAX_REGIONS, Save };

  RemoteRegions _regions;
  int _picked = 0;
  const char* _rows[2] = {};
  RemoteRegions::Phase _shown = RemoteRegions::Phase::Loading;
  lv_obj_t* _save = nullptr;

  void request() override;
  void fill();
  void tick() override;
  void tapped(int id) override;
  static void actionPicked(void* ctx, int row);
  static bool named(void* ctx, const char* text);
};

// Gives the repeater a new key pair, random or from a seed.
class RemoteIdentityScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  enum Tap { Random, Seed };
  static const int SEED_HEX = 64;

  RemoteCommand _cmd;
  char _key[129] = {};
  char _newPub[65] = {};

  void request() override;
  void fill();
  void ask();
  void tick() override;
  void tapped(int id) override;
  static bool seedEntered(void* ctx, const char* text);
  static void confirmed(void* ctx);
};

class RemoteNeighborsScreen : public RemoteScreen {
public:
  lv_obj_t* build(Nav* nav);

private:
  RemoteCommand _cmd;
  RemoteNeighbor _found[REMOTE_NEIGHBORS_MAX];

  void request() override;
  void fill(const char* reply);
  void tick() override;
};

}  // namespace touch
}  // namespace mishmesh

#endif
