#include "QuickToggles.h"
#include <stdio.h>
#include <mishmesh/core/Actions.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/SoundEngine.h>

namespace mishmesh {

int quickTiles(AppServices* app, QuickTile* out) {
  int n = 0;
  // No app (host tests) keeps every tile.
  if (app == nullptr || app->bleSupported()) out[n++] = QuickTile::Ble;
  out[n++] = QuickTile::Sound;
  out[n++] = QuickTile::Gps;
  out[n++] = QuickTile::Advert;
  out[n++] = QuickTile::Theme;
  return n;
}

const char* quickTileName(QuickTile t) {
  switch (t) {
    case QuickTile::Ble: return "Bluetooth";
    case QuickTile::Sound: return "Sound";
    case QuickTile::Gps: return "GPS";
    case QuickTile::Advert: return "Advert";
    default: return "Theme";
  }
}

bool quickTileOn(QuickTile t, AppServices* app, sound::SoundEngine* snd) {
  switch (t) {
    case QuickTile::Ble: return app && app->bleEnabled();
    case QuickTile::Sound: return snd && snd->volume() != sound::VolumeLevel::Mute;
    case QuickTile::Gps: return app && app->gpsEnabled();
    case QuickTile::Theme: return !uiPrefs().darkMode();
    default: return false;
  }
}

void quickTileState(QuickTile t, AppServices* app, sound::SoundEngine* snd, char* out, int cap) {
  switch (t) {
    case QuickTile::Ble:
      if (!(app && app->bleEnabled())) snprintf(out, cap, "off");
      else if (app->bleConnected()) snprintf(out, cap, "connected");
      // Waiting for a client: show what pairing asks for.
      else if (app->blePin()) snprintf(out, cap, "PIN %u", (unsigned)app->blePin());
      else snprintf(out, cap, "on");
      break;
    case QuickTile::Sound:
      snprintf(out, cap, "%s", volumeLevelName(snd ? (uint8_t)snd->volume() : 2));
      break;
    case QuickTile::Gps:
      if (app && !app->gpsSupported()) snprintf(out, cap, "none");
      else if (!(app && app->gpsEnabled())) snprintf(out, cap, "off");
      else if (!app->gpsHasFix()) snprintf(out, cap, "searching");
      else if (app->gpsSatellites() > 0) snprintf(out, cap, "%d sats", app->gpsSatellites());
      else snprintf(out, cap, "fix");
      break;
    case QuickTile::Advert:
      snprintf(out, cap, "hold: flood");
      break;
    default:
      snprintf(out, cap, "%s", uiPrefs().darkMode() ? "dark" : "light");
      break;
  }
}

const char* quickTileActivate(QuickTile t, bool longPress, AppServices* app, sound::SoundEngine* snd) {
  switch (t) {
    case QuickTile::Ble:
      if (!app) return nullptr;
      return toggleBle(app, nullptr) ? "Bluetooth on" : "Bluetooth off";
    case QuickTile::Sound:
      if (!snd) return nullptr;
      return volumeLevelName(cycleSoundVolume(app, snd, nullptr));
    case QuickTile::Gps:
      if (!app) return nullptr;
      if (!app->gpsSupported()) return "No GPS";
      app->setGpsEnabled(!app->gpsEnabled());
      return nullptr;
    case QuickTile::Advert:
      if (!app) return nullptr;
      if (!app->sendAdvert(longPress)) return "Advert failed";
      return longPress ? "Flood advert sent" : "Zero-hop advert sent";
    default:
      // The whole UI changing color is its own feedback.
      uiPrefs().setDarkMode(!uiPrefs().darkMode());
      return nullptr;
  }
}

}  // namespace mishmesh
