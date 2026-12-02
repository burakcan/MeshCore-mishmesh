// mishmesh/applets/RepeaterSettingsApplet.cpp
#include <mishmesh/applets/RepeaterSettingsApplet.h>
#include <mishmesh/applets/AppletChrome.h>
#include <mishmesh/applets/RepeaterSettingsPanel.h>
#include <mishmesh/applets/RepeaterActionsPanel.h>
#include <mishmesh/applets/RepeaterRadioPanel.h>
#include <mishmesh/applets/RepeaterTelemetryApplet.h>
#include <mishmesh/applets/RepeaterNeighborsApplet.h>
#include <mishmesh/applets/RepeaterRegionsApplet.h>
#include <mishmesh/applets/RepeaterAclApplet.h>
#include <mishmesh/applets/RepeaterIdentityApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/RemoteCatalog.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/text/Fonts.h>
#include <string.h>

namespace mishmesh {

namespace {
struct SettingsHubModel : ListModel {
  int count() const override { return remoteSectionCount(); }
  const char* label(int i) const override { return remoteSection(i).label; }
};
static SettingsHubModel s_hubModel;
}  // namespace

void RepeaterSettingsApplet::setTarget(const uint8_t* pubKey, const char* name) {
  setTargetFields(_pub, _name, sizeof(_name), pubKey, name);
}

void RepeaterSettingsApplet::onStart(AppletContext& ctx) {
  _host = ctx.host;
  _menu.setModel(&s_hubModel);
  _menu.resetSelection();
}

// Embedded-mode activation: update host reference. Menu state (current selection)
// is preserved across tab switches; onStart resets it on fresh hub open.
void RepeaterSettingsApplet::onShow(AppletContext& ctx) {
  _host = ctx.host;
}

int RepeaterSettingsApplet::onRender(Canvas& c) {
  return renderBody(c, 0, 0, c.width(), c.height());
}

// Embedded-mode render: draws the catalog list into the given sub-region.
int RepeaterSettingsApplet::renderBody(Canvas& c, int x, int y, int w, int h) {
  _menu.draw(c, x, y, w, h);
  return _menu.needsAnimation() ? ListMenu::TICK_MS : 1000;
}

template <class Panel> void RepeaterSettingsApplet::open(Panel& p) {
  p.setTarget(_pub, _name);
  if (_host) _host->push(&p);
}

bool RepeaterSettingsApplet::onInput(InputEvent ev) {
  if (_menu.onInput(ev)) return true;
  if (ev == InputEvent::Select) {
    const RemoteSection& e = remoteSection(_menu.selected());
    switch (e.kind) {
      case RemoteSection::Fields:
        repeaterSettingsPanel().setModel(e.fields, e.fieldCount, e.label);
        open(repeaterSettingsPanel());
        break;
      case RemoteSection::Radio:         open(repeaterRadioPanel()); break;
      case RemoteSection::AccessControl: open(repeaterAclApplet()); break;
      case RemoteSection::Identity:      open(repeaterIdentityApplet()); break;
      case RemoteSection::Regions:       open(repeaterRegionsApplet()); break;
      case RemoteSection::Telemetry:     open(repeaterTelemetryApplet()); break;
      case RemoteSection::Neighbors:     open(repeaterNeighborsApplet()); break;
      case RemoteSection::Actions:       open(repeaterActionsPanel()); break;
    }
    return true;
  }
  return false;   // Back bubbles to the management hub
}

RepeaterSettingsApplet& repeaterSettingsApplet() {
  static RepeaterSettingsApplet s_settings;
  return s_settings;
}

}  // namespace mishmesh
