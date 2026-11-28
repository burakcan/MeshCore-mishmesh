#pragma once

#ifdef ESP32

#include <FS.h>
#include <mishmesh/core/SdCard.h>

namespace mishmesh {

// SdCard over the ESP32 SD/MMC host in 1-bit mode.
class Esp32SdCard : public SdCard {
public:
  // detect is true while a card sits in the slot; nullptr when the board
  // cannot tell, and the card then counts as inserted until a mount fails.
  void begin(int clk, int cmd, int d0, bool (*detect)());
  // From the main loop: reads card detect every DETECT_MS.
  void poll(uint32_t nowMs);

  SdState state() const override { return _state; }
  bool mount() override;
  uint64_t totalBytes() override;
  uint64_t usedBytes() override;
  bool exists(const char* path) override;
  bool mkdir(const char* path) override;
  int openRead(const char* path) override;
  int openWrite(const char* path) override;
  int32_t size(int file) override;
  int read(int file, void* dst, int n) override;
  int write(int file, const void* src, int n) override;
  void close(int file) override;
  bool rename(const char* from, const char* to) override;
  bool remove(const char* path) override;

private:
  static const int FILES = 3;
  static const uint32_t DETECT_MS = 500;

  fs::File _files[FILES];
  bool (*_detect)() = nullptr;
  int _clk = -1, _cmd = -1, _d0 = -1;
  SdState _state = SdState::NoCard;
  uint8_t _absent = 0;    // consecutive reads with no card
  uint32_t _polledAt = 0;

  void unmount();
  int slot(fs::File f);
  fs::File* file(int h);
};

}  // namespace mishmesh

#endif
