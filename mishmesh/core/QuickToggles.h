#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

// The Home drawer's quick toggles, shared by both UIs. A tile's state text is
// the short part ("connected", "Mid", "5 sats"); each UI frames it.
enum class QuickTile : uint8_t { Ble, Sound, Gps, Advert, Theme };
static const int QUICK_TILE_COUNT = 5;

// The tiles this build shows, in order; Bluetooth only where it exists.
int quickTiles(AppServices* app, QuickTile* out);
const char* quickTileName(QuickTile t);
// Filled tile: on, audible, or light theme. Advert is an action, never on.
bool quickTileOn(QuickTile t, AppServices* app, sound::SoundEngine* snd);
void quickTileState(QuickTile t, AppServices* app, sound::SoundEngine* snd, char* out, int cap);
// Runs the tile. Returns what to tell the user, or nullptr when the tile's
// own change says it.
const char* quickTileActivate(QuickTile t, bool longPress, AppServices* app, sound::SoundEngine* snd);

}  // namespace mishmesh
