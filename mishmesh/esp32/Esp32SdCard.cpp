#ifdef ESP32

#include "Esp32SdCard.h"
#include <Arduino.h>
#include <SD_MMC.h>
#include <string.h>

namespace mishmesh {

void Esp32SdCard::begin(int clk, int cmd, int d0, bool (*detect)()) {
  _clk = clk;
  _cmd = cmd;
  _d0 = d0;
  _detect = detect;
  _state = _detect == nullptr || _detect() ? SdState::Inserted : SdState::NoCard;
  _polledAt = millis();
}

void Esp32SdCard::poll(uint32_t nowMs) {
  if (_detect == nullptr || _clk < 0 || nowMs - _polledAt < DETECT_MS) return;
  _polledAt = nowMs;
  // detect reads false on a failed bus read too: one miss is not a removal.
  bool in = _detect();
  _absent = in ? 0 : (uint8_t)(_absent < 2 ? _absent + 1 : 2);
  if (_absent >= 2 && _state != SdState::NoCard) {
    if (_state == SdState::Ready) unmount();
    _state = SdState::NoCard;
  } else if (in && _state == SdState::NoCard) {
    _state = SdState::Inserted;
  }
}

bool Esp32SdCard::mount() {
  if (_state == SdState::Ready) return true;
  if (_state != SdState::Inserted) return false;
  // A few files open at once: each one holds a FAT buffer in internal RAM.
  bool ok = SD_MMC.setPins(_clk, _cmd, _d0) && SD_MMC.begin("/sdcard", true, false, SDMMC_FREQ_DEFAULT, FILES) &&
            SD_MMC.cardType() != CARD_NONE;
  if (!ok) {
    SD_MMC.end();
    _state = SdState::Unreadable;
    return false;
  }
  _state = SdState::Ready;
  return true;
}

void Esp32SdCard::unmount() {
  for (auto& f : _files) f.close();
  SD_MMC.end();
}

uint64_t Esp32SdCard::totalBytes() { return ready() ? SD_MMC.totalBytes() : 0; }
uint64_t Esp32SdCard::usedBytes() { return ready() ? SD_MMC.usedBytes() : 0; }

bool Esp32SdCard::exists(const char* path) { return ready() && path != nullptr && SD_MMC.exists(path); }

bool Esp32SdCard::mkdir(const char* path) {
  if (!ready() || path == nullptr || path[0] != '/') return false;
  char buf[96];
  size_t n = strlen(path);
  if (n >= sizeof(buf)) return false;
  memcpy(buf, path, n + 1);
  while (n > 1 && buf[n - 1] == '/') buf[--n] = '\0';
  // FAT has no mkdir -p: make each level in turn.
  for (char* p = buf + 1;; p++) {
    if (*p != '/' && *p != '\0') continue;
    char c = *p;
    *p = '\0';
    if (!SD_MMC.exists(buf) && !SD_MMC.mkdir(buf)) return false;
    if (c == '\0') return true;
    *p = c;
  }
}

int Esp32SdCard::slot(fs::File f) {
  if (!f) return -1;
  for (int i = 0; i < FILES; i++) {
    if (!_files[i]) {
      _files[i] = f;
      return i;
    }
  }
  f.close();
  return -1;
}

fs::File* Esp32SdCard::file(int h) {
  if (!ready() || h < 0 || h >= FILES || !_files[h]) return nullptr;
  return &_files[h];
}

int Esp32SdCard::openRead(const char* path) {
  if (!ready() || path == nullptr || !SD_MMC.exists(path)) return -1;
  fs::File f = SD_MMC.open(path, FILE_READ);
  if (f && f.isDirectory()) {
    f.close();
    return -1;
  }
  return slot(f);
}

int Esp32SdCard::openWrite(const char* path) {
  if (!ready() || path == nullptr) return -1;
  const char* end = strrchr(path, '/');
  if (end != nullptr && end != path) {
    char dir[96];
    size_t n = (size_t)(end - path);
    if (n >= sizeof(dir)) return -1;
    memcpy(dir, path, n);
    dir[n] = '\0';
    if (!mkdir(dir)) return -1;
  }
  return slot(SD_MMC.open(path, FILE_WRITE));
}

int32_t Esp32SdCard::size(int h) {
  fs::File* f = file(h);
  return f ? (int32_t)f->size() : -1;
}

int Esp32SdCard::read(int h, void* dst, int n) {
  fs::File* f = file(h);
  if (f == nullptr || dst == nullptr || n < 0) return -1;
  return (int)f->read((uint8_t*)dst, (size_t)n);
}

int Esp32SdCard::write(int h, const void* src, int n) {
  fs::File* f = file(h);
  if (f == nullptr || src == nullptr || n < 0) return -1;
  size_t w = f->write((const uint8_t*)src, (size_t)n);
  return w == (size_t)n ? (int)w : -1;
}

void Esp32SdCard::close(int h) {
  if (h >= 0 && h < FILES) _files[h].close();
}

bool Esp32SdCard::rename(const char* from, const char* to) {
  if (!ready() || from == nullptr || to == nullptr || !SD_MMC.exists(from)) return false;
  // FAT refuses to rename onto an existing name.
  if (SD_MMC.exists(to) && !SD_MMC.remove(to)) return false;
  return SD_MMC.rename(from, to);
}

bool Esp32SdCard::remove(const char* path) {
  if (!ready() || path == nullptr) return false;
  return SD_MMC.remove(path) || SD_MMC.rmdir(path);
}

}  // namespace mishmesh

#endif
