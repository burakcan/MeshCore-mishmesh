#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>

namespace mishmesh {

// Boot-gate decision. state: 0 not started, 1 in progress, 2 done.
bool shouldShowOnboarding(uint8_t state, bool freshIdentity);

// What the first-boot setup collects. Nothing reaches the device until
// apply(), which writes only what differs and marks setup done.
struct SetupDraft {
  char name[32] = {};
  int preset = 0;       // index into PRESETS
  bool gps = false;
  int tzCity = -1;
  bool autoSync = true;

  void load(const AppServices& app);
  void apply(AppServices& app) const;
};

}  // namespace mishmesh
