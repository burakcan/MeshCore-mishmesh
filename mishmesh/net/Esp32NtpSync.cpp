#ifdef ESP32

#include "Esp32NtpSync.h"
#include <esp_sntp.h>
#include <sys/time.h>

namespace mishmesh {

// Anything earlier is a server or parse fault, not a real time.
static const uint32_t SANE_EPOCH = 1735689600;   // 1 Jan 2025

// Written from the lwIP task, read from the main loop.
static volatile uint32_t s_synced = 0;

static void onSync(struct timeval* tv) {
  if (tv && (uint32_t)tv->tv_sec > SANE_EPOCH) s_synced = (uint32_t)tv->tv_sec;
}

uint32_t Esp32NtpSync::loop(bool wanted) {
  if (wanted && !_running) {
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_setservername(0, "pool.ntp.org");
    esp_sntp_setservername(1, "time.google.com");
    esp_sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
    esp_sntp_set_time_sync_notification_cb(onSync);
    esp_sntp_init();
    _running = true;
  } else if (!wanted && _running) {
    // Stopped on every disconnect so the next link syncs at once instead of
    // waiting out the hourly poll.
    esp_sntp_stop();
    _running = false;
  }
  uint32_t t = s_synced;
  if (t) s_synced = 0;
  return t;
}

}  // namespace mishmesh

#endif
