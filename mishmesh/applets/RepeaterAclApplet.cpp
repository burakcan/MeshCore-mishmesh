// mishmesh/applets/RepeaterAclApplet.cpp
#include <mishmesh/applets/RepeaterAclApplet.h>
#include <mishmesh/applets/AppletChrome.h>
#include <mishmesh/applets/ContactsApplet.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/text/Fonts.h>
#include <mishmesh/widgets/Modal.h>
#include <string.h>
#include <stdio.h>

namespace mishmesh {

static const char* roleName(uint8_t p) {
  switch (p & 3) { case 1: return "RO"; case 2: return "RW"; case 3: return "Admin"; default: return "-"; }
}

const char* RepeaterAclApplet::ListModel_::label(int i) const {
  static char buf[24];
  const AccessListView& v = p->_acl.list();
  if (i >= v.count) return "Add user";
  char h[13]; aclKeyHex(v.entries[i].pubkey, h);
  snprintf(buf, sizeof(buf), "%s %s", h, roleName(v.entries[i].perms));
  return buf;
}

static StaticListModel s_levelModel(ACL_LEVEL_LABELS, ACL_LEVEL_COUNT);

void RepeaterAclApplet::setTarget(const uint8_t* pubKey, const char* name) {
  setTargetFields(_pub, _name, sizeof(_name), pubKey, name);
}

void RepeaterAclApplet::onStart(AppletContext& ctx) {
  _host = ctx.host; _svc = ctx.contacts; _app = ctx.app;
  _model.p = this;
  _menu.setModel(&_model); _menu.resetSelection();
  _levelMenu.setModel(&s_levelModel);
  _phase = Phase::List; _pickReady = false;
  _acl.begin(_svc, _pub, _host ? _host->nowMs() : 0);
  if (_host) _host->requestRender();
}

void RepeaterAclApplet::onForeground() {
  if (_phase == Phase::Picking) {
    if (_pickReady) { _pickReady = false; _levelMenu.resetSelection(); _phase = Phase::Level; }
    else _phase = Phase::List;   // pick cancelled
  }
}

void RepeaterAclApplet::onPicked(void* ctx, const uint8_t* pubKey) {
  auto* self = static_cast<RepeaterAclApplet*>(ctx);
  memcpy(self->_target, pubKey, 6);
  self->_pickReady = true;
}

int RepeaterAclApplet::onRender(Canvas& c) {
  const int w = c.width(), h = c.height();
  const Font* cap = fontCaption();
  int caph = c.lineHeight(cap);

  _acl.poll(c.now());
  const RemoteAcl::Phase ap = _acl.phase();

  int bh = drawTopBar(c, _bar, _name[0] ? _name : "Access", _app, w);
  int top = bh + 1, bottom = h - caph - 1;
  if (ap == RemoteAcl::Phase::Loading) {
    c.drawTextCentered(fontBody(), 0, top, w, bottom - top, "Loading...", DisplayDriver::LIGHT);
  } else {
    _menu.draw(c, 0, top, w, bottom - top);
    const char* status = ap == RemoteAcl::Phase::Working ? "Working..."
                       : _acl.error()[0]                  ? _acl.error()
                       : _acl.list().count == 0           ? "No users" : "";
    c.drawText(cap, 2, bottom, status, DisplayDriver::LIGHT, TextAlign::Left);
  }
  if (_phase == Phase::Level) {
    Canvas box = drawModalChrome(c, 0, _levelMenu.contentHeight(c) + 4);
    _levelMenu.draw(box, 2, 2, box.width() - 4, box.height() - 4);
  }

  if (ap != RemoteAcl::Phase::Ready) return 150;
  return (_menu.needsAnimation() || _levelMenu.needsAnimation()) ? ListMenu::TICK_MS : 1000;
}

bool RepeaterAclApplet::onInput(InputEvent ev) {
  if (_phase == Phase::Level) {
    if (_levelMenu.onInput(ev)) return true;
    if (ev == InputEvent::Select) {
      _acl.setPerms(_target, aclLevelPerms(_levelMenu.selected()), _host ? _host->nowMs() : 0);
      _phase = Phase::List;
      if (_host) _host->requestRender();
      return true;
    }
    if (ev == InputEvent::Back) { _phase = Phase::List; return true; }
    return true;   // modal
  }
  if (_menu.onInput(ev)) return true;
  if (ev == InputEvent::Select) {
    int sel = _menu.selected();
    if (sel < _acl.list().count) {                       // edit an entry
      memcpy(_target, _acl.list().entries[sel].pubkey, 6);
      _levelMenu.resetSelection(); _phase = Phase::Level;
    } else {                                        // Add user -> contact picker
      contactsApplet().configurePick(&RepeaterAclApplet::onPicked, this);
      _phase = Phase::Picking;
      if (_host) _host->push(&contactsApplet());
    }
    return true;
  }
  return false;   // Back bubbles
}

RepeaterAclApplet& repeaterAclApplet() {
  static RepeaterAclApplet s_acl;
  return s_acl;
}

}  // namespace mishmesh
