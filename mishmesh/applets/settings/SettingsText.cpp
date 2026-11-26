#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/Actions.h>   // volumeLevelName
#include <stdio.h>

namespace mishmesh {

void battCalLabel(char* out, uint16_t cap, int pct, uint16_t mv) {
  snprintf(out, cap, "%d%%  %u.%02uV", pct,
           (unsigned)(mv / 1000), (unsigned)((mv % 1000) / 10));
}

const char* battModeLabel(int mode) {
  return mode == 1 ? "Percent" : mode == 2 ? "Voltage" : "Gauge";
}

// 1..3 ring through Mute.
const char* ringVolumeName(uint8_t v) {
  return v == 0 ? "System" : volumeLevelName(v);
}

const char* const PATH_HASH_INFO = "1 byte is safest. 2/3 need fw 1.14+ repeaters.";

const char* pathHashLabel(uint8_t mode) {
  switch (mode) {
    case 1:  return "2 byte";
    case 2:  return "3 byte";
    default: return "1 byte";
  }
}

// "142.3K", or "--" when zero (unknown).
static void fmtBytes(char* buf, int n, uint32_t bytes) {
  if (bytes == 0) { snprintf(buf, n, "--"); return; }
  snprintf(buf, n, "%u.%uK", (unsigned)(bytes / 1024),
           (unsigned)((bytes % 1024) * 10 / 1024));
}

int formatSystemStats(const SystemStats& s, char out[][SYSSTATS_LINE_LEN], int maxLines) {
  int n = 0;
  char v[12];
#define SS_EMIT(...) do { if (n < maxLines) snprintf(out[n++], SYSSTATS_LINE_LEN, __VA_ARGS__); } while (0)
  fmtBytes(v, sizeof(v), s.heapFreeBytes);    SS_EMIT("Heap free: %s", v);
  fmtBytes(v, sizeof(v), s.heapMinFreeBytes); SS_EMIT("Heap min: %s", v);
  if (s.heapTotalBytes) { fmtBytes(v, sizeof(v), s.heapTotalBytes); SS_EMIT("Heap total: %s", v); }
  SS_EMIT("Contacts: %u/%u", (unsigned)s.contactsUsed, (unsigned)s.contactsMax);
  if (s.storageTotalKb)
    SS_EMIT("Storage: %u/%uK", (unsigned)s.storageUsedKb, (unsigned)s.storageTotalKb);
  else
    SS_EMIT("Storage: --");
  if (s.batteryMv == 0)
    SS_EMIT("Battery: --");
  else
    SS_EMIT("Battery: %u.%02uV", (unsigned)(s.batteryMv / 1000),
            (unsigned)((s.batteryMv % 1000) / 10));
  if (s.mcuTempC10 != INT16_MIN) {
    int t = s.mcuTempC10;
    const char* sign = t < 0 ? "-" : "";
    if (t < 0) t = -t;
    SS_EMIT("MCU temp: %s%d.%dC", sign, t / 10, t % 10);
  }
  uint32_t mins = s.uptimeSecs / 60;
  SS_EMIT("Uptime: %uh %02um", (unsigned)(mins / 60), (unsigned)(mins % 60));
  if (s.meshcoreVersion) SS_EMIT("meshcore: %s", s.meshcoreVersion);
  if (s.mishmeshVersion) SS_EMIT("mishmesh: %s", s.mishmeshVersion);
#undef SS_EMIT
  return n;
}

}  // namespace mishmesh
