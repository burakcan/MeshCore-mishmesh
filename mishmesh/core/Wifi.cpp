#include "Wifi.h"
#include <string.h>
#include <mishmesh/core/AppletStorage.h>
#include <mishmesh/core/StrUtil.h>

namespace mishmesh {

const int WifiService::MAX_SAVED;
const int WifiService::MAX_SEEN;
const int WifiService::PASSWORD_MAX;
const uint32_t WifiService::CONNECT_TIMEOUT_MS;
const uint32_t WifiService::RESCAN_MS;
const uint32_t WifiService::SCAN_RETRY_MS;

static const char* const SAVED_KEY[WifiService::MAX_SAVED] = {"wifi0", "wifi1", "wifi2", "wifi3", "wifi4"};
static const char* const ON_KEY = "wifion";

void WifiService::begin(WifiDriver* driver, AppletStorage* storage) {
  _drv = driver;
  _st = storage;
  loadSaved();
  uint8_t on = 0;
  if (_st != nullptr && _st->load(ON_KEY, &on, 1) == 1 && on) setEnabled(true);
}

// A slot holds "ssid\0password"; a lone zero byte is an empty slot (storage has
// no delete).
void WifiService::loadSaved() {
  _savedCount = 0;
  if (_st == nullptr) return;
  for (int i = 0; i < MAX_SAVED; i++) {
    uint8_t buf[sizeof(Saved)] = {0};
    uint8_t n = _st->load(SAVED_KEY[i], buf, sizeof(buf) - 1);
    if (n < 2 || buf[0] == 0) continue;
    Saved& s = _saved[_savedCount++];
    copyStr(s.ssid, sizeof(s.ssid), (const char*)buf);
    size_t len = strlen((const char*)buf);
    copyStr(s.password, sizeof(s.password), len + 1 < n ? (const char*)buf + len + 1 : "");
  }
}

void WifiService::storeSaved() {
  if (_st == nullptr) return;
  for (int i = 0; i < MAX_SAVED; i++) {
    uint8_t buf[sizeof(Saved)] = {0};
    uint8_t n = 1;
    if (i < _savedCount) {
      size_t a = strlen(_saved[i].ssid), b = strlen(_saved[i].password);
      memcpy(buf, _saved[i].ssid, a);
      memcpy(buf + a + 1, _saved[i].password, b);
      n = (uint8_t)(a + 1 + b);
    }
    _st->save(SAVED_KEY[i], buf, n);
  }
}

int WifiService::findSaved(const char* ssid) const {
  for (int i = 0; i < _savedCount; i++)
    if (strcmp(_saved[i].ssid, ssid) == 0) return i;
  return -1;
}

void WifiService::setEnabled(bool on) {
  if (on == _enabled) return;
  _enabled = on;
  if (_st != nullptr) {
    uint8_t b = on ? 1 : 0;
    _st->save(ON_KEY, &b, 1);
  }
  if (_drv != nullptr) {
    if (!on) _drv->disconnect();
    _drv->power(on);
  }
  _ssid[0] = '\0';
  _failed[0] = '\0';
  _seenCount = 0;
  _scanning = false;
  if (on) {
    _state = WifiState::Searching;
    _pickAfterScan = true;
    _nextScan = _now;
  } else {
    _state = WifiState::Off;
  }
  changed();
}

int8_t WifiService::rssi() const { return online() && _drv != nullptr ? _drv->rssi() : 0; }

void WifiService::address(char* out, int cap) const {
  if (cap <= 0) return;
  out[0] = '\0';
  if (online() && _drv != nullptr) _drv->address(out, cap);
}

void WifiService::scan() {
  // The radio refuses to scan while it is joining a network.
  if (!_enabled || _scanning || _drv == nullptr || _state == WifiState::Connecting) return;
  _drv->startScan();
  _scanning = true;
  changed();
}

void WifiService::join(const char* ssid, const char* password) {
  if (ssid == nullptr || ssid[0] == '\0') return;
  int i = findSaved(ssid);
  Saved s;
  copyStr(s.ssid, sizeof(s.ssid), ssid);
  copyStr(s.password, sizeof(s.password), password != nullptr ? password : "");
  // Most recent first; the oldest falls off the end when full.
  int from = i >= 0 ? i : (_savedCount < MAX_SAVED ? _savedCount++ : MAX_SAVED - 1);
  for (int k = from; k > 0; k--) _saved[k] = _saved[k - 1];
  _saved[0] = s;
  storeSaved();
  if (!_enabled) setEnabled(true);
  _failed[0] = '\0';
  connectTo(0);
}

bool WifiService::joinSaved(const char* ssid) {
  int i = findSaved(ssid);
  if (i < 0 || !_enabled) return false;
  _failed[0] = '\0';
  connectTo(i);
  return true;
}

void WifiService::forget(const char* ssid) {
  int i = findSaved(ssid);
  if (i < 0) return;
  for (int k = i; k < _savedCount - 1; k++) _saved[k] = _saved[k + 1];
  _savedCount--;
  storeSaved();
  if (strcmp(_ssid, ssid) == 0 && _state != WifiState::Off) {
    if (_drv != nullptr) _drv->disconnect();
    _ssid[0] = '\0';
    _state = WifiState::Searching;
    _nextScan = _now;
    _pickAfterScan = true;
  }
  sortSeen();
  changed();
}

void WifiService::connectTo(int i) {
  if (_drv == nullptr) return;
  if (_state == WifiState::Connected || _state == WifiState::Connecting) _drv->disconnect();
  copyStr(_ssid, sizeof(_ssid), _saved[i].ssid);
  _drv->connect(_saved[i].ssid, _saved[i].password);
  _state = WifiState::Connecting;
  _since = _now;
  _pickAfterScan = false;
  sortSeen();
  changed();
}

// The strongest saved network in range, skipping one that just failed while
// another is there.
void WifiService::pick() {
  int best = -1, fallback = -1;
  int8_t bestRssi = -128, fallbackRssi = -128;
  for (int i = 0; i < _seenCount; i++) {
    const WifiNetwork& n = _seen[i];
    int s = findSaved(n.ssid);
    if (s < 0) continue;
    if (strcmp(n.ssid, _failed) == 0) {
      if (fallback < 0 || n.rssi > fallbackRssi) fallback = s, fallbackRssi = n.rssi;
    } else if (best < 0 || n.rssi > bestRssi) {
      best = s, bestRssi = n.rssi;
    }
  }
  if (best < 0) best = fallback;
  if (best >= 0) connectTo(best);
  else _nextScan = _now + RESCAN_MS;
}

void WifiService::readScan(int n) {
  _seenCount = 0;
  for (int i = 0; i < n; i++) {
    WifiNetwork w;
    memset(&w, 0, sizeof(w));
    if (!_drv->scanResult(i, w) || w.ssid[0] == '\0') continue;
    // One row per name, the strongest access point.
    int dup = -1;
    for (int k = 0; k < _seenCount; k++)
      if (strcmp(_seen[k].ssid, w.ssid) == 0) dup = k;
    if (dup >= 0) {
      if (w.rssi > _seen[dup].rssi) _seen[dup].rssi = w.rssi;
      continue;
    }
    if (_seenCount < MAX_SEEN) _seen[_seenCount++] = w;
  }
  sortSeen();
}

static int rank(const WifiNetwork& n, const char* current) {
  if (current[0] != '\0' && strcmp(n.ssid, current) == 0) return 0;
  return n.saved ? 1 : 2;
}

void WifiService::sortSeen() {
  for (int i = 0; i < _seenCount; i++) {
    _seen[i].saved = findSaved(_seen[i].ssid) >= 0;
    _seen[i].failed = _failed[0] != '\0' && strcmp(_seen[i].ssid, _failed) == 0;
  }
  for (int i = 1; i < _seenCount; i++) {
    WifiNetwork v = _seen[i];
    int r = rank(v, _ssid);
    int k = i - 1;
    while (k >= 0) {
      int rk = rank(_seen[k], _ssid);
      if (rk < r || (rk == r && _seen[k].rssi >= v.rssi)) break;
      _seen[k + 1] = _seen[k];
      k--;
    }
    _seen[k + 1] = v;
  }
}

void WifiService::loop(uint32_t nowMs) {
  _now = nowMs;
  if (!_enabled || _drv == nullptr) return;

  if (_scanning) {
    int n = _drv->scanDone();
    if (n == -2) {
      // A failed scan says nothing about what is in range: keep the last list.
      _scanning = false;
      if (_pickAfterScan) _nextScan = nowMs + SCAN_RETRY_MS;
      changed();
    } else if (n >= 0) {
      _scanning = false;
      readScan(n);
      changed();
      if (_pickAfterScan && _state == WifiState::Searching) {
        _pickAfterScan = false;
        pick();
      }
    }
  }

  switch (_state) {
    case WifiState::Connecting:
      if (_drv->linked()) {
        _state = WifiState::Connected;
        _failed[0] = '\0';
        sortSeen();
        changed();
      } else if (nowMs - _since >= CONNECT_TIMEOUT_MS) {
        // A wrong password looks the same as a weak signal: give up for now.
        _drv->disconnect();
        copyStr(_failed, sizeof(_failed), _ssid);
        _ssid[0] = '\0';
        _state = WifiState::Searching;
        _nextScan = nowMs + RESCAN_MS;
        sortSeen();
        changed();
      }
      break;
    case WifiState::Connected:
      if (!_drv->linked()) {
        _ssid[0] = '\0';
        _state = WifiState::Searching;
        _nextScan = nowMs;
        sortSeen();
        changed();
      }
      break;
    case WifiState::Searching:
      if (!_scanning && _savedCount > 0 && (int32_t)(nowMs - _nextScan) >= 0) {
        _pickAfterScan = true;
        scan();
      }
      break;
    default:
      break;
  }
}

}  // namespace mishmesh
