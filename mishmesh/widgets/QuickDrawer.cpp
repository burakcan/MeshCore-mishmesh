#include <mishmesh/widgets/QuickDrawer.h>
#include <mishmesh/core/QuickToggles.h>
#include <mishmesh/core/AppletHost.h>
#include <mishmesh/core/Anim.h>
#include <mishmesh/core/Canvas.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/SoundEngine.h>
#include <mishmesh/text/Fonts.h>
#include <stdio.h>
#include <string.h>

namespace mishmesh {

static const int TILE = 18;      // tile box, 12px glyph + 3px padding
static const int GAP = 4;        // leaves 2px for the focus ring between tiles
static const int ICON_PAD = 3;

void QuickDrawer::bind(const AppletContext& ctx) {
  _app = ctx.app;
  _sound = ctx.sound;
  _host = ctx.host;
}

void QuickDrawer::rebuildTiles() {
  QuickTile tiles[QUICK_TILE_COUNT];
  _ntiles = quickTiles(_app, tiles);
  for (int i = 0; i < _ntiles; i++) _tiles[i] = (uint8_t)tiles[i];
}

void QuickDrawer::open() {
  rebuildTiles();
  _open = true;
  _sel = 0;
}

void QuickDrawer::closeNow() {
  _open = false;
  _h = 0;
}

uint16_t QuickDrawer::tileIcon(int t) const {
  switch (t) {
    case Ble:    return (uint16_t)Icon::Bluetooth;
    case Sound:  return (uint16_t)((_sound && _sound->volume() == sound::VolumeLevel::Mute)
                                       ? Icon::VolumeMute : Icon::Volume);
    case Gps:    return (uint16_t)Icon::Gps;
    case Advert: return (uint16_t)Icon::Radio;
    default:     return (uint16_t)(uiPrefs().darkMode() ? Icon::Moon : Icon::Sun);
  }
}

bool QuickDrawer::tileOn(int t) const { return quickTileOn((QuickTile)t, _app, _sound); }

// Mono frames the shared state as "Name - state"; a pairing PIN reads better
// on its own.
void QuickDrawer::stateLabel(int t, char* out, int cap) const {
  char st[24];
  quickTileState((QuickTile)t, _app, _sound, st, sizeof(st));
  if (t == Ble && st[0] == 'P') snprintf(out, cap, "BT %s", st);
  else snprintf(out, cap, "%s - %s", quickTileName((QuickTile)t), st);
}

void QuickDrawer::activate(bool longPress) {
  const char* msg = quickTileActivate((QuickTile)_tiles[_sel], longPress, _app, _sound);
  if (msg && _host) _host->postToast(msg);
}

bool QuickDrawer::onInput(InputEvent ev) {
  if (!isOpen()) return false;
  switch (ev) {
    case InputEvent::NavLeft:
      _sel = (_sel + _ntiles - 1) % _ntiles;
      return true;
    case InputEvent::NavRight:
    case InputEvent::NavDown:
      _sel = (_sel + 1) % _ntiles;
      return true;
    case InputEvent::Select:
      activate(false);
      return true;
    case InputEvent::SelectLong:
      activate(true);
      return true;
    case InputEvent::Back:
    case InputEvent::BackLong:
    case InputEvent::NavUp:
      _open = false;
      return true;
    default:
      return true;   // swallow everything while open (incl. NavDown)
  }
}

void QuickDrawer::draw(Canvas& c) {
  _h = approach(_h, _open ? PANEL_H : 0, 8);
  if (_h <= 0) return;
  int w = c.width();
  int top = _h - PANEL_H;          // slides down: content anchored to panel top

  c.fillRect(0, 0, w, _h, DisplayDriver::DARK);            // blank behind the shade
  c.fillRect(0, _h - 1, w, 1, DisplayDriver::LIGHT);       // shade bottom edge

  int rowW = _ntiles * TILE + (_ntiles - 1) * GAP;
  int x0 = (w - rowW) / 2;
  for (int i = 0; i < _ntiles; i++) {
    int t = _tiles[i];
    int tx = x0 + i * (TILE + GAP);
    int ty = top + 4;
    // Fill is state: on = inverted tile, off/action = outline. Focus is the ring.
    if (tileOn(t)) {
      c.fillRect(tx, ty, TILE, TILE, DisplayDriver::LIGHT);
      c.drawGlyph(iconFont(), tx + ICON_PAD, ty + ICON_PAD,
                  tileIcon(t), DisplayDriver::DARK);
    } else {
      c.drawRoundRect(tx, ty, TILE, TILE, DisplayDriver::LIGHT);
      c.drawGlyph(iconFont(), tx + ICON_PAD, ty + ICON_PAD,
                  tileIcon(t), DisplayDriver::LIGHT);
    }
    if (i == _sel)
      c.drawRoundRect(tx - 2, ty - 2, TILE + 4, TILE + 4, DisplayDriver::LIGHT);
  }

  char st[28];
  stateLabel(_tiles[_sel], st, sizeof(st));
  c.drawTextEllipsized(fontBody(), w / 2, top + 4 + TILE + 4, w - 8, st,
                       DisplayDriver::LIGHT, TextAlign::Center);
}

}  // namespace mishmesh
