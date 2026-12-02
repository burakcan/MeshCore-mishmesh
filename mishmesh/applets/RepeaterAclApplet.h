// mishmesh/applets/RepeaterAclApplet.h
#pragma once
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/RemoteAcl.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/StatusBar.h>

namespace mishmesh {

// Lists a repeater's ACL (binary GET_ACCESS_LIST) and adds/changes/removes clients via
// setperm (CLI). Add opens the contact picker. Launch-only. Host-safe.
class RepeaterAclApplet : public Applet {
public:
  enum class Phase : uint8_t { List, Level, Picking };

  RepeaterAclApplet() : Applet("Access") {}
  void  setTarget(const uint8_t* pubKey, const char* name);
  void  onStart(AppletContext& ctx) override;
  void  onForeground() override;
  int   onRender(Canvas& c) override;
  bool  onInput(InputEvent ev) override;
  int   entryCountForTest() const { return _acl.list().count; }
  int   entryPermsForTest(int i) const { return (i >= 0 && i < _acl.list().count) ? _acl.list().entries[i].perms : -1; }
  Phase phaseForTest() const { return _phase; }
  bool  loadingForTest() const { return _acl.phase() == RemoteAcl::Phase::Loading; }

private:
  AppletHost*      _host = nullptr;
  ContactsService* _svc = nullptr;
  AppServices*     _app = nullptr;
  uint8_t  _pub[6] = {0};
  char     _name[32] = {0};
  RemoteAcl _acl;
  StatusBar _bar;
  uint8_t  _target[6] = {0};       // pubkey being edited (entry or picked)
  bool     _pickReady = false;
  Phase    _phase = Phase::List;
  ListMenu _menu;
  ListMenu _levelMenu;

  struct ListModel_ : ListModel {   // entries + "Add user"
    RepeaterAclApplet* p = nullptr;
    int count() const override { return p->_acl.list().count + 1; }
    const char* label(int i) const override;
  } _model;

  static void onPicked(void* ctx, const uint8_t* pubKey);
};

RepeaterAclApplet& repeaterAclApplet();

}  // namespace mishmesh
