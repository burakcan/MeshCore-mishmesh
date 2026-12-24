#pragma once

// With MISHMESH_GLOBALS_IN_PSRAM the two largest globals (the mesh state with its
// contact table, and the UI) are built in PSRAM, leaving the internal RAM to WiFi,
// Bluetooth and the display. PSRAM is already on the heap when global constructors
// run (SPIRAM_BOOT_INIT).

#include <esp_heap_caps.h>
#include <new>
#include <utility>

namespace mishmesh {

template <typename T, typename... A> T& inPsram(A&&... a) {
  void* p = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM);
  if (p == nullptr) p = ::operator new(sizeof(T));
  return *new (p) T(std::forward<A>(a)...);
}

}
