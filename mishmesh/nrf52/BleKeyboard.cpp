#ifdef MISHMESH_BLE_KEYBOARD

#include <mishmesh/nrf52/BleKeyboard.h>
#include <bluefruit.h>
#include <utility/bonding.h>
#include <InternalFileSystem.h>

namespace mishmesh {

static const uint32_t SEARCH_MS        = 60000;
static const uint32_t CONNECT_MS       = 6000;
static const uint32_t SECURE_MS        = 10000;
static const uint32_t SECURE_PAIR_MS   = 40000;   // long enough to type a passkey
static const uint32_t RETRY_MS         = 2000;

static const uint16_t APPEARANCE_HID      = 0x03C0;
static const uint16_t APPEARANCE_KEYBOARD = 0x03C1;
static const uint8_t PROTOCOL_BOOT = 0;

static const uint8_t REPORT_SLOTS = 5;

struct BleKeyboard::Client {
  BLEClientService hid{UUID16_SVC_HUMAN_INTERFACE_DEVICE};
  BLEClientCharacteristic protocol{UUID16_CHR_PROTOCOL_MODE};
  BLEClientCharacteristic boot{UUID16_CHR_BOOT_KEYBOARD_INPUT_REPORT};
  BLEClientCharacteristic reports[REPORT_SLOTS] = {
    {UUID16_CHR_REPORT}, {UUID16_CHR_REPORT}, {UUID16_CHR_REPORT}, {UUID16_CHR_REPORT}, {UUID16_CHR_REPORT}
  };
  ble_gap_id_key_t peer = {};
  uint8_t advBuf[BLE_GAP_SCAN_BUFFER_MAX];
  ble_data_t adv = {};
};

static BleKeyboard* s_self = nullptr;

void BleKeyboard::enter(Phase p) {
  _phaseSince = millis();
  _phase = p;
}

void BleKeyboard::begin() {
  s_self = this;
  _client = new Client();
  _client->hid.begin();
  _client->protocol.begin(&_client->hid);
  _client->boot.begin(&_client->hid);
  for (auto& r : _client->reports) r.begin(&_client->hid);

  // Straight on the BLE task: queueing the bytes is all it does.
  auto onKeys = [](BLEClientCharacteristic*, uint8_t* data, uint16_t len) {
    s_self->_keys.onReport(data, len);
  };
  _client->boot.setNotifyCallback(onKeys, false);
  for (auto& r : _client->reports) r.setNotifyCallback(onKeys, false);

  Bluefruit.Scanner.restartOnDisconnect(false);
  Bluefruit.Scanner.setRxCallback([](ble_gap_evt_adv_report_t* r) { s_self->onReport(r); });
  Bluefruit.Central.setConnectCallback([](uint16_t conn) { s_self->onConnect(conn); });
  Bluefruit.Central.setDisconnectCallback([](uint16_t conn, uint8_t) { s_self->onDisconnect(conn); });
  loadBond();
}

// Bluefruit files a bond as [len][bond_keys_t][len][name], one file per peer.
void BleKeyboard::loadBond() {
  using namespace Adafruit_LittleFS_Namespace;
  bool found = false;
  File dir(BOND_DIR_CNTR, FILE_O_READ, InternalFS);
  File f(InternalFS);
  while (dir && !found && (f = dir.openNextFile(FILE_O_READ))) {
    bond_keys_t keys;
    if (f.read() == (int)sizeof(keys) && f.read(&keys, sizeof(keys)) == (int)sizeof(keys)) {
      _client->peer = keys.peer_id;
      const int len = f.read();
      const int n = len > 0 ? f.read(_name, min(len, (int)sizeof(_name) - 1)) : 0;
      _name[n > 0 ? n : 0] = 0;
      found = true;
    }
    f.close();
  }
  dir.close();
  if (!found) _name[0] = 0;
  _bonded = found;
}

BtKeyboardState BleKeyboard::state() const {
  if (_phase == Phase::Ready) return BtKeyboardState::Connected;
  if (_searching) return _picked >= 0 ? BtKeyboardState::Pairing : BtKeyboardState::Searching;
  if (!_bonded) return BtKeyboardState::Unpaired;
  return _phase > Phase::Scanning ? BtKeyboardState::Connecting : BtKeyboardState::Disconnected;
}

void BleKeyboard::startSearch() {
  if (_bonded || _client == nullptr || _searching) return;
  _picked = -1;
  _foundCount = 0;
  _searchRestart = true;   // loop() has the clock
  _searching = true;
}

void BleKeyboard::forget() {
  _searching = false;
  Bluefruit.Central.clearBonds();
  _bonded = false;
  _name[0] = 0;
  drop();
}

void BleKeyboard::drop() {
  if (_conn != BLE_CONN_HANDLE_INVALID)
    sd_ble_gap_disconnect(_conn, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
}

// Not Bluefruit.Scanner.start(): that blinks the connection LED for as long as it
// runs, and this scan runs whenever the keyboard is away.
bool BleKeyboard::startScan() {
  ble_gap_scan_params_t p = {};
  p.active = _searching;   // names are often only in the scan response
  p.filter_policy = BLE_GAP_SCAN_FP_ACCEPT_ALL;
  p.scan_phys = BLE_GAP_PHY_1MBPS;
  p.interval = MS1000TO625(_searching ? 100 : 640);
  p.window = MS1000TO625(_searching ? 50 : 30);
  _client->adv.p_data = _client->advBuf;
  _client->adv.len = sizeof(_client->advBuf);
  _scanIsSearch = _searching;
  enter(Phase::Scanning);   // before the first report can arrive
  if (sd_ble_gap_scan_start(&p, &_client->adv) == NRF_SUCCESS) return true;
  enter(Phase::Idle);
  return false;
}

void BleKeyboard::loop(uint32_t nowMs, bool enabled) {
  if (_client == nullptr) return;
  if (_searchRestart) {
    _searchRestart = false;
    _searchSince = nowMs;
  }
  // A keyboard that has already answered gets to finish.
  if (_searching && _phase <= Phase::Scanning && nowMs - _searchSince > SEARCH_MS) _searching = false;
  if (!enabled) _searching = false;

  const bool wanted = enabled && (_searching || _bonded);
  const uint32_t inPhase = millis() - _phaseSince;
  switch (_phase) {
    case Phase::Idle:
      if (wanted && (int32_t)(nowMs - _retryAt) >= 0 && !startScan()) _retryAt = nowMs + RETRY_MS;
      break;

    case Phase::Scanning:
      if (!wanted || _scanIsSearch != _searching) {
        enter(Phase::Idle);
        sd_ble_gap_scan_stop();
      }
      break;

    case Phase::Connecting:
      // Cancelling fails once the link is up; onConnect() is then on its way.
      if ((!wanted || inPhase > CONNECT_MS) && sd_ble_gap_connect_cancel() == NRF_SUCCESS) {
        _picked = -1;
        enter(Phase::Idle);
      }
      break;

    case Phase::Securing: {
      ble_gap_conn_sec_t sec;
      BLEConnection* c = Bluefruit.Connection(_conn);
      // A new link is encrypted before its keys are exchanged. Waiting for the
      // bond too keeps subscribe() behind Bluefruit's queued write of it.
      if (sd_ble_gap_conn_sec_get(_conn, &sec) == NRF_SUCCESS && sec.sec_mode.lv > 1 &&
          c != nullptr && c->bonded()) {
        enter(Phase::Subscribing);
        // Discovery waits on replies, so it runs on the callback task.
        ada_callback(NULL, 0, +[]() { s_self->subscribe(); });
      } else if (!wanted || inPhase > (_provisional ? SECURE_PAIR_MS : SECURE_MS)) {
        drop();
      }
      break;
    }

    case Phase::Subscribing:
    case Phase::Ready:
      if (!enabled || (_provisional && !_searching)) drop();
      break;
  }
}

static bool offersKeyboard(const ble_gap_evt_adv_report_t* r) {
  if (!r->type.connectable && !r->type.scan_response) return false;
  if (!Bluefruit.Scanner.checkReportForUuid(r, BLEUuid(UUID16_SVC_HUMAN_INTERFACE_DEVICE))) return false;
  // One that is not discoverable is looking for its own host, not for us.
  uint8_t flags = 0;
  if (!r->type.scan_response &&
      Bluefruit.Scanner.parseReportByType(r, BLE_GAP_AD_TYPE_FLAGS, &flags, 1) &&
      (flags & (BLE_GAP_ADV_FLAG_LE_LIMITED_DISC_MODE | BLE_GAP_ADV_FLAG_LE_GENERAL_DISC_MODE)) == 0)
    return false;
  // Mice and remotes advertise the same service.
  uint16_t look = APPEARANCE_KEYBOARD;
  Bluefruit.Scanner.parseReportByType(r, BLE_GAP_AD_TYPE_APPEARANCE, (uint8_t*)&look, sizeof(look));
  return look == APPEARANCE_KEYBOARD || look == APPEARANCE_HID;
}

static bool sameDevice(const ble_gap_addr_t& seen, const ble_gap_id_key_t& bonded) {
  if (seen.addr_type == BLE_GAP_ADDR_TYPE_RANDOM_PRIVATE_RESOLVABLE)
    return Bluefruit.Security.resolveAddress(&seen, &bonded.id_info);
  return memcmp(seen.addr, bonded.id_addr_info.addr, BLE_GAP_ADDR_LEN) == 0;
}

static bool sameAddress(const ble_gap_addr_t& a, const ble_gap_addr_t& b) {
  return a.addr_type == b.addr_type && memcmp(a.addr, b.addr, BLE_GAP_ADDR_LEN) == 0;
}

void BleKeyboard::note(const ble_gap_evt_adv_report_t* r) {
  int i = 0;
  while (i < _foundCount && !sameAddress(_found[i].addr, r->peer_addr)) i++;
  if (i == MAX_FOUND) return;
  Found& f = _found[i];
  if (i == _foundCount) {
    if (!offersKeyboard(r)) return;
    f.addr = r->peer_addr;
    const uint8_t* a = f.addr.addr;
    snprintf(f.name, sizeof(f.name), "%02X:%02X:%02X:%02X:%02X:%02X", a[5], a[4], a[3], a[2], a[1], a[0]);
  }
  // The advert and its scan response arrive as two reports; either may name it.
  uint8_t name[BLE_GAP_ADV_SET_DATA_SIZE_MAX];
  uint8_t n = Bluefruit.Scanner.parseReportByType(r, BLE_GAP_AD_TYPE_COMPLETE_LOCAL_NAME, name, sizeof(name));
  if (n == 0) n = Bluefruit.Scanner.parseReportByType(r, BLE_GAP_AD_TYPE_SHORT_LOCAL_NAME, name, sizeof(name));
  if (n > 0) {
    if (n >= sizeof(f.name)) n = sizeof(f.name) - 1;
    memcpy(f.name, name, n);
    f.name[n] = 0;
  }
  if (i == _foundCount) _foundCount = _foundCount + 1;
}

void BleKeyboard::onReport(ble_gap_evt_adv_report_t* r) {
  if (_phase != Phase::Scanning) return;
  bool take = false;
  if (_searching) {
    note(r);
    take = _picked >= 0 && r->type.connectable && sameAddress(r->peer_addr, _found[_picked].addr);
  } else {
    take = _bonded && r->type.connectable && sameDevice(r->peer_addr, _client->peer);
  }
  if (take) {
    ble_gap_scan_params_t scan = {};
    scan.scan_phys = BLE_GAP_PHY_1MBPS;
    scan.interval = scan.window = MS1000TO625(60);
    ble_gap_conn_params_t conn = {};
    conn.min_conn_interval = MS100TO125(15);
    conn.max_conn_interval = MS100TO125(30);
    conn.conn_sup_timeout = 400;   // 4 s, in 10 ms units
    enter(Phase::Connecting);
    if (sd_ble_gap_connect(&r->peer_addr, &scan, &conn, CONN_CFG_CENTRAL) == NRF_SUCCESS) return;
    enter(Phase::Scanning);
  }
  sd_ble_gap_scan_start(NULL, &_client->adv);   // a scan pauses on every report
}

void BleKeyboard::onConnect(uint16_t conn) {
  _conn = conn;
  enter(Phase::Securing);
  BLEConnection* c = Bluefruit.Connection(conn);
  if (c == nullptr || c->bonded()) return;   // Bluefruit encrypts with the stored key
  if (!_searching) {
    drop();
    return;
  }
  _provisional = true;
  // Our own parameters rather than Bluefruit.Security's, which hold the phone
  // link to a PIN. Most keyboards pair without one; those that insist get to
  // type the PIN that the phone would.
  ble_gap_sec_params_t sec = {};
  sec.bond = 1;
#ifdef NRF_CRYPTOCELL
  sec.lesc = 1;
#endif
  sec.io_caps = BLE_GAP_IO_CAPS_DISPLAY_ONLY;
  sec.min_key_size = 7;
  sec.max_key_size = 16;
  sec.kdist_own.enc = sec.kdist_own.id = 1;
  sec.kdist_peer.enc = sec.kdist_peer.id = 1;
  sd_ble_gap_authenticate(conn, &sec);
}

void BleKeyboard::subscribe() {
  const uint16_t conn = _conn;
  bool ok = false;
  if (conn != BLE_CONN_HANDLE_INVALID && _client->hid.discover(conn)) {
    BLEClientCharacteristic* chrs[2 + REPORT_SLOTS] = { &_client->protocol, &_client->boot };
    for (uint8_t i = 0; i < REPORT_SLOTS; i++) chrs[2 + i] = &_client->reports[i];
    Bluefruit.Discovery.discoverCharacteristic(conn, chrs, 2 + REPORT_SLOTS);

    // The boot report has one fixed layout. Some keyboards ignore the switch and
    // keep using their own reports, so those are listened to as well; the same
    // key seen twice is still one press.
    if (_client->boot.discovered()) {
      if (_client->protocol.discovered()) _client->protocol.write8(PROTOCOL_BOOT);
      ok = _client->boot.enableNotify();
    }
    for (auto& r : _client->reports)
      if (r.discovered() && r.enableNotify()) ok = true;
  }
  if (_conn != conn || conn == BLE_CONN_HANDLE_INVALID) return;   // hung up meanwhile
  if (!ok) {
    drop();
    return;
  }
  _provisional = false;
  enter(Phase::Ready);
  _searching = false;
  _picked = -1;
  loadBond();
}

void BleKeyboard::onDisconnect(uint16_t conn) {
  if (conn != _conn) return;
  _conn = BLE_CONN_HANDLE_INVALID;
  _keys.onDisconnect();
  if (_provisional) Bluefruit.Central.clearBonds();   // it bonded and then turned out unusable
  _provisional = false;
  _picked = -1;                                       // back to the list, with time to pick again
  _searchRestart = true;
  loadBond();   // Bluefruit drops a bond the keyboard no longer honours
  _retryAt = millis() + RETRY_MS;
  enter(Phase::Idle);
}

}  // namespace mishmesh
#endif
