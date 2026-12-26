#pragma once

#include <stdint.h>

namespace mishmesh {

enum class BtKeyboardState : uint8_t { Unpaired, Searching, Pairing, Disconnected, Connecting, Connected };

// The one Bluetooth keyboard the device remembers.
struct BtKeyboard {
  virtual ~BtKeyboard() {}
  virtual BtKeyboardState state() const = 0;
  virtual const char* name() const = 0;   // "" until one has been paired
  virtual void startSearch() = 0;         // ends by itself after a while
  virtual void stopSearch() = 0;          // also abandons a pairing in progress
  // Keyboards seen by the search, in the order they turned up. The user picks:
  // the first to answer may well be a neighbour's.
  virtual int foundCount() const = 0;
  virtual const char* foundName(int i) const = 0;
  virtual void pair(int i) = 0;
  virtual void forget() = 0;
};

}  // namespace mishmesh
