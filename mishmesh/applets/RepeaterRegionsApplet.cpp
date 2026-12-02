// mishmesh/applets/RepeaterRegionsApplet.cpp
#include <mishmesh/applets/RepeaterRegionsApplet.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/applets/AppletChrome.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/text/Fonts.h>

namespace mishmesh {

const char* RepeaterRegionsApplet::Model::label(int i) const {
  if (i < p->_regions.count()) return p->_regions.name(i);
  int a = i - p->_regions.count();
  return a == 0 ? "Add region" : a == 1 ? "Delete region" : "Save";
}

void RepeaterRegionsApplet::setTarget(const uint8_t* pubKey, const char* name) {
  setTargetFields(_pub, _name, sizeof(_name), pubKey, name);
}

void RepeaterRegionsApplet::onStart(AppletContext& ctx) {
  _host = ctx.host; _svc = ctx.contacts; _app = ctx.app;
  _model.p = this;
  _menu.setModel(&_model);
  _menu.resetSelection();
  _regions.begin(_svc, _pub, now());
  if (_host) _host->requestRender();
}

uint32_t RepeaterRegionsApplet::now() const { return _host ? _host->nowMs() : 0; }

void RepeaterRegionsApplet::onKeypadDone(void* ctx, const char* text) {
  auto* self = static_cast<RepeaterRegionsApplet*>(ctx);
  if (text && text != self->_scratch) {
    copyStr(self->_scratch, sizeof(self->_scratch), text);
  }
  if (!self->_scratch[0]) return;
  if (self->_kpDelete) self->_regions.remove(self->_scratch, self->now());
  else self->_regions.add(self->_scratch, self->now());
}

int RepeaterRegionsApplet::onRender(Canvas& c) {
  const int w = c.width(), h = c.height();
  const Font* cap = fontCaption();
  int caph = c.lineHeight(cap);

  _regions.poll(c.now());
  if (_regions.takeSaved() && _host) _host->postToast(_regions.error()[0] ? "Save failed" : "Saved");
  const RemoteRegions::Phase rp = _regions.phase();

  int bh = drawTopBar(c, _bar, _name[0] ? _name : "Regions", _app, w);
  int top = bh + 1, bottom = h - caph - 1;
  if (rp == RemoteRegions::Phase::Loading) {
    c.drawTextCentered(fontBody(), 0, top, w, bottom - top, "Loading...", DisplayDriver::LIGHT);
  } else {
    _menu.draw(c, 0, top, w, bottom - top);
    const char* status = rp == RemoteRegions::Phase::Working ? "Working..." : _regions.error();
    c.drawText(cap, 2, bottom, status, DisplayDriver::LIGHT, TextAlign::Left);
  }

  if (rp != RemoteRegions::Phase::Ready) return 150;
  return _menu.needsAnimation() ? ListMenu::TICK_MS : 1000;
}

bool RepeaterRegionsApplet::onInput(InputEvent ev) {
  if (_menu.onInput(ev)) return true;
  if (ev == InputEvent::Select) {
    int sel = _menu.selected();
    if (sel < _regions.count()) {
      _regions.toggle(sel, now());
      if (_host) _host->requestRender();
    } else {
      int a = sel - _regions.count();
      if (a == 2) {
        _regions.save(now());
        if (_host) _host->requestRender();
        return true;
      }
      _kpDelete = (a == 1);
      _scratch[0] = 0;
      keypadApplet().configure(_scratch, sizeof(_scratch) - 1, _kpDelete ? "Delete region" : "Region name",
                               &RepeaterRegionsApplet::onKeypadDone, this);
      if (_host) _host->push(&keypadApplet());
    }
    return true;
  }
  return false;   // Back bubbles
}

RepeaterRegionsApplet& repeaterRegionsApplet() {
  static RepeaterRegionsApplet s_regions;
  return s_regions;
}

}  // namespace mishmesh
