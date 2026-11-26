#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>

namespace mishmesh {

namespace sound { class SoundEngine; }

// The Home drawer's quick toggles, shared by both UIs. A tile's state text is
// the short part ("connected", "Mid", "5 sats"); each UI frames it.
enum class QuickTile : uint8_t { Ble, Sound, Gps, Advert, Theme, Wifi, Rotate };
static const int QUICK_TILE_COUNT = 7;

// The tiles this build shows, in order; Bluetooth, WiFi and Rotate only where
// they exist.
int quickTiles(AppServices* app, QuickTile* out);
const char* quickTileName(QuickTile t);
// Filled tile: on, audible, light theme, or portrait. Advert is an action, never on.
bool quickTileOn(QuickTile t, AppServices* app, sound::SoundEngine* snd);
// sentence capitalizes the state's own words; a network name stays as it is.
void quickTileState(QuickTile t, AppServices* app, sound::SoundEngine* snd, char* out, int cap,
                    bool sentence = false);
// Runs the tile. Returns what to tell the user, or nullptr when the tile's
// own change says it.
const char* quickTileActivate(QuickTile t, bool longPress, AppServices* app, sound::SoundEngine* snd);

}  // namespace mishmesh
