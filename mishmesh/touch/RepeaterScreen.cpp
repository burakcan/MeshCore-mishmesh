#ifdef MISHMESH_TOUCH_UI

#include "RepeaterScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/RemoteCatalog.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;

// In the catalog's order.
static const Icon SECTION_ICONS[] = {Icon::IdCard, Icon::Radar, Icon::User, Icon::Pin, Icon::Megaphone,
                                     Icon::Repeat, Icon::Key, Icon::Shield, Icon::Fingerprint, Icon::Map,
                                     Icon::Thermometer, Icon::Waypoints, Icon::Tag, Icon::Zap};
static const int SECTION_ICON_COUNT = sizeof(SECTION_ICONS) / sizeof(SECTION_ICONS[0]);

lv_obj_t* RepeaterScreen::build(ContactsService* svc, AppServices* app, Nav* nav, const uint8_t* key) {
  _svc = svc;
  _app = app;
  memcpy(_pub, key, PUBKEY_LEN);
  _cmd = RemoteCommand();
  ContactView v;
  lv_obj_t* scr = open(nav, findContact(svc, _pub, 6, v) ? v.name : "Repeater");
  lv_obj_t* list = settingsList(scr);
  row(list, "Status", Status, true, (int)Icon::Activity);
  row(list, "Command line", Console, true, (int)Icon::Terminal);
  groupGap(list);
  for (int i = 0; i < remoteSectionCount(); i++) {
    const RemoteSection& s = remoteSection(i);
    if (s.kind == RemoteSection::Actions) continue;   // the rows below
    row(list, s.label, i, true, (int)(i < SECTION_ICON_COUNT ? SECTION_ICONS[i] : Icon::Settings));
  }
  groupGap(list);
  row(list, "Send advert", SendAdvert, false, (int)Icon::Send);
  row(list, "Sync clock", SyncClock, false, (int)Icon::Clock);
  lv_obj_t* reboot = row(list, "Reboot", Reboot, false, (int)Icon::Power);
  setColor(lv_obj_get_child(reboot, 0), Token::Danger);
  setColor(lv_obj_get_child(reboot, 1), Token::Danger);
  return scr;
}

void RepeaterScreen::run(const char* cmd, const char* done) {
  if (_cmd.busy()) {
    _nav->toast("Still waiting for a reply");
    return;
  }
  _done = done;
  _cmd.send(_svc, _pub, cmd, lv_tick_get());
  loading(true);
  watch(200);
}

void RepeaterScreen::tick() {
  RemoteCommand::State st = _cmd.poll(lv_tick_get());
  if (st == RemoteCommand::State::Waiting) return;
  unwatch();
  loading(false);
  if (st == RemoteCommand::State::NotSent) _nav->toast("Not sent");
  else if (st == RemoteCommand::State::NoReply) _nav->toast("No reply");
  // An error comes back as text and says more than we could.
  else _nav->toast(strncmp(_cmd.reply(), "OK", 2) == 0 ? _done : _cmd.reply());
}

void RepeaterScreen::tapped(int id) {
  char cmd[24];
  switch (id) {
    case Status: _nav->openRemote(RemotePage::Status); return;
    case Console: _nav->openRemote(RemotePage::Console); return;
    case SendAdvert: run("advert", "Advert sent"); return;
    case SyncClock:
      snprintf(cmd, sizeof(cmd), "time %lu", (unsigned long)(_app ? _app->epochSeconds() : 0));
      run(cmd, "Clock set");
      return;
    case Reboot:
      _nav->confirm("Reboot repeater?", "It is off the air for a few seconds.", "Reboot", rebootConfirmed, this);
      return;
    default: break;
  }
  switch (remoteSection(id).kind) {
    case RemoteSection::Fields: _nav->openRemote(RemotePage::Fields, id); break;
    case RemoteSection::Radio: _nav->openRemote(RemotePage::Radio); break;
    case RemoteSection::AccessControl: _nav->openRemote(RemotePage::AccessControl); break;
    case RemoteSection::Identity: _nav->openRemote(RemotePage::Identity); break;
    case RemoteSection::Regions: _nav->openRemote(RemotePage::Regions); break;
    case RemoteSection::Neighbors: _nav->openRemote(RemotePage::Neighbors); break;
    case RemoteSection::Telemetry: _nav->openTelemetry(_pub); break;
    default: break;
  }
}

// It goes down before it could answer.
void RepeaterScreen::rebootConfirmed(void* ctx) {
  RepeaterScreen* self = (RepeaterScreen*)ctx;
  bool ok = self->_svc->sendCliCommand(self->_pub, "reboot");
  self->_nav->toast(ok ? "Rebooting" : "Not sent");
}

}  // namespace touch
}  // namespace mishmesh

#endif
