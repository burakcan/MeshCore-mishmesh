#include <mishmesh/applets/settings/SetupDraft.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/core/NameValidation.h>
#include <mishmesh/core/StrUtil.h>
#include <string.h>

namespace mishmesh {

bool shouldShowOnboarding(uint8_t state, bool freshIdentity) {
  if (state == 2) return false;
  if (state == 1) return true;
  return freshIdentity;
}

void SetupDraft::load(const AppServices& app) {
  *this = SetupDraft();
  copyStr(name, sizeof(name), app.nodeName());
  gps = app.gpsEnabled();
  tzCity = app.tzCityIndex();
  autoSync = app.autoTimeSync();
  RadioConfig cfg = {};
  int m = app.radioConfig(cfg) ? matchPreset(cfg.freqMhz, cfg.bwKhz, cfg.sf, cfg.cr) : -1;
  if (m >= 0) preset = m;
}

void SetupDraft::apply(AppServices& app) const {
  const char* current = app.nodeName() ? app.nodeName() : "";
  if (isValidNodeName(name) && strcmp(name, current) != 0) app.setNodeName(name);
  RadioConfig cfg = {};
  int was = app.radioConfig(cfg) ? matchPreset(cfg.freqMhz, cfg.bwKhz, cfg.sf, cfg.cr) : -1;
  if (preset >= 0 && preset < PRESET_COUNT && preset != was) {
    const RadioPreset& p = PRESETS[preset];
    cfg.freqMhz = p.freq;
    cfg.bwKhz = p.bw;
    cfg.sf = p.sf;
    cfg.cr = p.cr;
    app.setRadioConfig(cfg);
  }
  if (app.gpsSupported() && gps != app.gpsEnabled()) app.setGpsEnabled(gps);
  if (tzCity >= 0 && tzCity != app.tzCityIndex()) app.setTzCity(tzCity);
  if (autoSync != app.autoTimeSync()) app.setAutoTimeSync(autoSync);
  app.markOnboardingComplete();
}

}  // namespace mishmesh
