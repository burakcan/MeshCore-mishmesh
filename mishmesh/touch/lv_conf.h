#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#ifdef MISHMESH_LV_PROFILE
  #define LV_MEM_SIZE (1536U * 1024U)
#else
  #define LV_MEM_SIZE (256U * 1024U)
#endif
#define LV_MEM_ADR 0
#define LV_MEM_POOL_INCLUDE <esp_heap_caps.h>
#define LV_MEM_POOL_ALLOC(size) heap_caps_malloc(size, MALLOC_CAP_SPIRAM)

#define LV_DEF_REFR_PERIOD 16
#define LV_DPI_DEF 160

#define LV_USE_OS LV_OS_NONE

// Dev builds only: LVGL's own trace of every draw step, sent with "PROF".
#ifdef MISHMESH_LV_PROFILE
  #define LV_USE_PROFILER 1
  #define LV_USE_PROFILER_BUILTIN 1
  #define LV_PROFILER_BUILTIN_BUF_SIZE (1024 * 1024)
  #define LV_PROFILER_BUILTIN_DEFAULT_ENABLE 0
  #define LV_PROFILER_INCLUDE "src/misc/lv_profiler_builtin.h"
  #define LV_PROFILER_EVENT 0
  #define LV_PROFILER_TIMER 0
  #define LV_PROFILER_STYLE 1
#endif
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1

#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

// No LVGL theme: every look comes from mishmesh/touch/Theme, and a theme's
// styles on each object only slow down style lookups while drawing.
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0

// The picture of a screen that slides in.
#define LV_USE_SNAPSHOT 1

// Channel share QR code.
#define LV_USE_QRCODE 1

// Color emoji (mishmesh/touch/emoji) as a fallback font of images.
#define LV_USE_IMGFONT 1

#endif
