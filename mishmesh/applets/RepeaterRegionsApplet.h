// mishmesh/applets/RepeaterRegionsApplet.h
#pragma once
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/RemoteRegions.h>
#include <mishmesh/applets/KeypadApplet.h>
#include <mishmesh/widgets/ListMenu.h>
#include <mishmesh/widgets/StatusBar.h>

namespace mishmesh {

// Lists a repeater's regions (allow/deny flood) and adds/deletes/saves, over the CLI
// channel. Launch-only. Host-safe. No firmware changes.
class RepeaterRegionsApplet : public Applet {
public:
  RepeaterRegionsApplet() : Applet("Regions") {}
  void setTarget(const uint8_t* pubKey, const char* name);
  void onStart(AppletContext& ctx) override;
  int  onRender(Canvas& c) override;
  bool onInput(InputEvent ev) override;

  int  regionCountForTest() const { return _regions.count(); }
  const char* regionNameForTest(int i) const { return _regions.name(i); }
  bool regionAllowedForTest(int i) const { return _regions.allowed(i); }
  bool isLoadingForTest() const { return _regions.phase() == RemoteRegions::Phase::Loading; }
  bool saveRowIsButtonForTest() const { return _model.isButton(_regions.count() + 2); }

private:
  AppletHost*      _host = nullptr;
  ContactsService* _svc = nullptr;
  AppServices*     _app = nullptr;
  uint8_t  _pub[6] = {0};
  char     _name[32] = {0};
  RemoteRegions _regions;
  StatusBar _bar;
  char     _scratch[RemoteRegions::NAME_CAP] = {0};
  bool     _kpDelete = false;
  ListMenu _menu;

  struct Model : ListModel {
    RepeaterRegionsApplet* p = nullptr;
    int count() const override { return p->_regions.count() + 3; }        // regions + Add + Delete + Save
    const char* label(int i) const override;
    bool isToggle(int i) const override { return i < p->_regions.count(); }
    bool toggleState(int i) const override { return p->_regions.allowed(i); }
    bool isButton(int i) const override { return i == p->_regions.count() + 2; }  // Save row
  } _model;

  uint32_t now() const;
  static void onKeypadDone(void* ctx, const char* text);
};

RepeaterRegionsApplet& repeaterRegionsApplet();

}  // namespace mishmesh
