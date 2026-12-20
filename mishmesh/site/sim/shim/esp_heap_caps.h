#pragma once

#include <stdlib.h>

#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_DMA 0
#define MALLOC_CAP_INTERNAL 0

inline void* heap_caps_malloc(size_t n, int caps) { return malloc(n); }
inline void* heap_caps_aligned_alloc(size_t align, size_t n, int caps) {
  return aligned_alloc(align, (n + align - 1) / align * align);
}
inline void heap_caps_free(void* p) { free(p); }
