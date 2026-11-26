#ifdef ESP32

#include "Esp32WifiDriver.h"
#include <WiFi.h>
#include <string.h>
#include <mishmesh/core/StrUtil.h>

namespace mishmesh {

// DHCP names are letters, digits and hyphens.
void Esp32WifiDriver::setHostname(const char* name) {
  int o = 0;
  for (const char* p = name; *p && o < (int)sizeof(_hostname) - 1; p++) {
    char c = *p;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) _hostname[o++] = c;
    else if (o > 0 && _hostname[o - 1] != '-') _hostname[o++] = '-';
  }
  while (o > 0 && _hostname[o - 1] == '-') o--;
  _hostname[o] = '\0';
}

void Esp32WifiDriver::power(bool on) {
  if (on == _on) return;
  _on = on;
  if (!on) {
    WiFi.mode(WIFI_OFF);
    return;
  }
  if (_hostname[0]) WiFi.setHostname(_hostname);
  WiFi.mode(WIFI_STA);
  // WifiService decides when and where to rejoin.
  WiFi.setAutoReconnect(false);
  // Modem sleep is what lets Bluetooth share the radio.
  WiFi.setSleep(true);
}

void Esp32WifiDriver::connect(const char* ssid, const char* password) {
  WiFi.begin(ssid, password != nullptr && password[0] ? password : nullptr);
}

void Esp32WifiDriver::disconnect() {
  if (_on) WiFi.disconnect(false, false);
}

bool Esp32WifiDriver::linked() const { return _on && WiFi.status() == WL_CONNECTED; }

int8_t Esp32WifiDriver::rssi() const { return (int8_t)WiFi.RSSI(); }

void Esp32WifiDriver::address(char* out, int cap) const {
  IPAddress a = WiFi.localIP();
  snprintf(out, cap, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
}

void Esp32WifiDriver::startScan() {
  WiFi.scanDelete();
  // The core gives up after 20x the per-channel time. A full sweep here takes
  // ~7 s, so the default 300 ms (6 s) always ended as a failed, empty scan.
  WiFi.scanNetworks(true, false, false, 700);
}

int Esp32WifiDriver::scanDone() {
  int16_t n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return -1;
  return n < 0 ? -2 : n;
}

bool Esp32WifiDriver::scanResult(int i, WifiNetwork& out) {
  const wifi_ap_record_t* r = (const wifi_ap_record_t*)WiFi.getScanInfoByIndex(i);
  if (r == nullptr) return false;
  copyStr(out.ssid, sizeof(out.ssid), (const char*)r->ssid);
  out.rssi = r->rssi;
  out.secure = r->authmode != WIFI_AUTH_OPEN;
  return true;
}

}  // namespace mishmesh

#endif
