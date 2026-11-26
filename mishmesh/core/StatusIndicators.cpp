#include <mishmesh/core/StatusIndicators.h>

namespace mishmesh {

int collectIndicators(const AppServices* app, bool muted, const ClockService& clock,
                      IndicatorState* out, int cap) {
  int n = 0;
  auto add = [&](Indicator what, bool emphasised) {
    if (n < cap) out[n++] = IndicatorState{what, emphasised};
  };
  if (muted) add(Indicator::Muted, false);
  if (app && app->gpsEnabled()) add(Indicator::Gps, app->gpsHasFix());
  if (app && app->bleEnabled()) add(Indicator::Bluetooth, app->bleConnected());
  if (app && app->wifiEnabled()) add(Indicator::Wifi, app->wifiOnline());
  if (app && app->repeaterMode()) add(Indicator::Repeater, false);
  if (clock.alarmEnabled()) add(Indicator::Alarm, false);
  if (clock.tmRunning() || clock.tmPaused()) add(Indicator::Timer, false);
  if (clock.pmActive()) add(Indicator::Pomodoro, false);
  if (clock.swRunning()) add(Indicator::Stopwatch, false);
  return n;
}

}  // namespace mishmesh
