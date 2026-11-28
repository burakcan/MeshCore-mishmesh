#pragma once

#include <stdint.h>

namespace mishmesh {

enum class SdState : uint8_t {
  NoCard,     // slot empty
  Inserted,   // a card is there, not mounted yet
  Ready,      // mounted
  Unreadable, // a card is there and would not mount
};

// The SD card slot, for files too big for the flash filesystem. Owned once by
// the adapter and reached through AppServices::sdCard() (nullptr on a board
// without a slot). A missing or unreadable card is an ordinary state: file
// calls then fail without side effects. Each feature keeps to its own folder
// (e.g. /mishmesh/wallpaper/).
//
// state() is cheap: the adapter polls card detect a few times a second and
// unmounts a pulled card. Nothing mounts on its own; mount() blocks the
// caller (up to a few hundred ms) and belongs where a short stall is
// expected, such as a screen opening or a wallpaper rebuild, never per frame.
// A card that failed to mount stays Unreadable until it is reinserted.
// Mounting and opening allocate heap inside the filesystem driver, the
// hot-plug exception to allocating only at begin.
//
// Paths are absolute on the card. Files are small int handles, -1 on
// failure; a few can be open at once. Removing the card closes every handle,
// and a later open may get the same number back, so drop handles when
// state() leaves Ready.
struct SdCard {
  virtual ~SdCard() {}
  virtual SdState state() const = 0;
  bool ready() const { return state() == SdState::Ready; }
  // Mounts an inserted card; true when Ready afterwards.
  virtual bool mount() = 0;
  virtual uint64_t totalBytes() = 0;
  virtual uint64_t usedBytes() = 0;
  uint64_t freeBytes() { return totalBytes() - usedBytes(); }
  virtual bool exists(const char* path) = 0;
  // Makes missing parents too; true when the directory exists afterwards.
  virtual bool mkdir(const char* path) = 0;
  virtual int openRead(const char* path) = 0;
  // Creates or truncates, making missing parent directories.
  virtual int openWrite(const char* path) = 0;
  virtual int32_t size(int file) = 0;
  // Bytes moved, short or 0 at the end, -1 on error.
  virtual int read(int file, void* dst, int n) = 0;
  virtual int write(int file, const void* src, int n) = 0;
  virtual void close(int file) = 0;
  // Replaces `to` when it exists: FAT cannot rename onto a name, so the old
  // file is removed first, and a failure between the two leaves only `from`.
  virtual bool rename(const char* from, const char* to) = 0;
  virtual bool remove(const char* path) = 0;
};

}  // namespace mishmesh
