#pragma once

#ifdef ESP32

#include <mishmesh/core/Wifi.h>

namespace mishmesh {

// WifiService's radio on the ESP32, over Arduino's WiFi. Powered off, the
// driver is deinitialized and its internal RAM goes back to the heap.
class Esp32WifiDriver : public WifiDriver {
public:
  // The name the network sees (DHCP); set before the first power on.
  void setHostname(const char* name);
  void power(bool on) override;
  void connect(const char* ssid, const char* password) override;
  void disconnect() override;
  bool linked() const override;
  int8_t rssi() const override;
  void address(char* out, int cap) const override;
  void startScan() override;
  int scanDone() override;
  bool scanResult(int i, WifiNetwork& out) override;

private:
  char _hostname[32] = {0};
  bool _on = false;
};

}  // namespace mishmesh

#endif
