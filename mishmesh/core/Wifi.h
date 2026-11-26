#pragma once

#include <stdint.h>

namespace mishmesh {

struct AppletStorage;

struct WifiNetwork {
  char ssid[33];
  int8_t rssi;
  bool secure;
  bool saved;    // filled by WifiService, not the driver
  bool failed;   // the last attempt to join it timed out
};

enum class WifiState : uint8_t { Off, Searching, Connecting, Connected };

// The radio underneath: ESP32 WiFi on the device, a fake in host tests. All
// calls come from the main loop and must not block.
struct WifiDriver {
  virtual ~WifiDriver() {}
  virtual void power(bool on) = 0;
  virtual void connect(const char* ssid, const char* password) = 0;
  virtual void disconnect() = 0;
  virtual bool linked() const = 0;   // associated and has an address
  virtual int8_t rssi() const = 0;
  virtual void address(char* out, int cap) const = 0;
  virtual void startScan() = 0;
  // -1 while a scan runs, -2 when it failed, else how many results
  // scanResult() can read.
  virtual int scanDone() = 0;
  virtual bool scanResult(int i, WifiNetwork& out) = 0;
};

// WiFi for the whole UI: the on/off switch, saved networks, joining the
// strongest one in range, and the list a settings screen shows. Anything that
// needs the internet asks online() and watches seq().
class WifiService {
public:
  static const int MAX_SAVED = 5;
  static const int MAX_SEEN = 20;
  static const int PASSWORD_MAX = 63;
  static const uint32_t CONNECT_TIMEOUT_MS = 15000;
  // Nothing saved in range (or a join just failed): look again this often.
  static const uint32_t RESCAN_MS = 30000;
  static const uint32_t SCAN_RETRY_MS = 3000;

  void begin(WifiDriver* driver, AppletStorage* storage);
  void loop(uint32_t nowMs);

  bool enabled() const { return _enabled; }
  void setEnabled(bool on);
  WifiState state() const { return _state; }
  bool online() const { return _state == WifiState::Connected; }
  // The network joined or being joined; "" otherwise.
  const char* ssid() const { return _ssid; }
  int8_t rssi() const;
  void address(char* out, int cap) const;

  void scan();
  bool scanning() const { return _scanning; }
  // Networks in range: the current one first, then saved ones, then by signal.
  int networkCount() const { return _seenCount; }
  const WifiNetwork& network(int i) const { return _seen[i]; }

  // Saves the network (most recent first) and joins it now.
  void join(const char* ssid, const char* password);
  bool joinSaved(const char* ssid);
  void forget(const char* ssid);
  bool isSaved(const char* ssid) const { return findSaved(ssid) >= 0; }
  int savedCount() const { return _savedCount; }

  // Bumps whenever anything a screen shows changes.
  uint32_t seq() const { return _seq; }

private:
  struct Saved {
    char ssid[33];
    char password[PASSWORD_MAX + 1];
  };

  WifiDriver* _drv = nullptr;
  AppletStorage* _st = nullptr;
  bool _enabled = false;
  WifiState _state = WifiState::Off;
  bool _scanning = false;
  bool _pickAfterScan = false;
  uint32_t _now = 0;
  uint32_t _since = 0;
  uint32_t _nextScan = 0;
  uint32_t _seq = 0;
  char _ssid[33] = {0};
  char _failed[33] = {0};
  Saved _saved[MAX_SAVED];
  int _savedCount = 0;
  WifiNetwork _seen[MAX_SEEN];
  int _seenCount = 0;

  int findSaved(const char* ssid) const;
  void connectTo(int savedIndex);
  void pick();
  void readScan(int n);
  void sortSeen();
  void loadSaved();
  void storeSaved();
  void changed() { _seq++; }
};

}  // namespace mishmesh
