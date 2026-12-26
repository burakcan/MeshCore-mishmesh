#pragma once

#include <ble_gap.h>
#include <mishmesh/core/BtKeyboard.h>
#include <mishmesh/core/HidKeyboardSource.h>

namespace mishmesh {

// A Bluetooth LE keyboard as a second link next to the phone's. A new one is
// only taken when the user picks it from a search; after that nothing but the
// bonded one is looked for, and with none bonded the radio does not scan at all.
class BleKeyboard : public BtKeyboard {
public:
  explicit BleKeyboard(HidKeyboardSource& keys) : _keys(keys) {}

  // After Bluefruit.begin(), which must have reserved a central link.
  void begin();
  // `enabled` follows the device's Bluetooth switch.
  void loop(uint32_t nowMs, bool enabled);

  BtKeyboardState state() const override;
  const char* name() const override { return _name; }
  void startSearch() override;
  void stopSearch() override { _searching = false; }
  int foundCount() const override { return _foundCount; }
  const char* foundName(int i) const override { return i >= 0 && i < _foundCount ? _found[i].name : ""; }
  void pair(int i) override { if (i >= 0 && i < _foundCount) _picked = i; }
  void forget() override;

private:
  enum class Phase : uint8_t { Idle, Scanning, Connecting, Securing, Subscribing, Ready };
  struct Client;   // GATT client objects, allocated in begin()
  struct Found { ble_gap_addr_t addr; char name[24]; };
  static const int MAX_FOUND = 8;

  HidKeyboardSource& _keys;
  Client* _client = nullptr;
  // Moved on by both the UI loop and Bluefruit's callback task.
  volatile Phase _phase = Phase::Idle;
  volatile bool _searching = false;
  volatile bool _bonded = false;
  volatile bool _provisional = false;   // bonding, but not yet proven to be usable
  volatile int8_t _picked = -1;         // index into _found
  volatile uint8_t _foundCount = 0;
  Found _found[MAX_FOUND];
  volatile uint16_t _conn = 0xFFFF;
  volatile uint32_t _phaseSince = 0;
  bool _scanIsSearch = false;
  volatile bool _searchRestart = false;
  uint32_t _searchSince = 0;
  uint32_t _retryAt = 0;
  char _name[24] = {0};

  void enter(Phase p);
  void loadBond();
  bool startScan();
  void drop();
  void note(const ble_gap_evt_adv_report_t* r);
  void onReport(ble_gap_evt_adv_report_t* r);
  void onConnect(uint16_t conn);
  void onDisconnect(uint16_t conn);
  void subscribe();
};

}  // namespace mishmesh
