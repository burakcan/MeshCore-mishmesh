#ifdef MISHMESH_TOUCH_UI

#include "LvPort.h"
#include "ScreenSlide.h"
#include "ScrollShift.h"
#include "Splash.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>
#ifdef MISHMESH_LV_PROFILE
  #include <src/debugging/profiler/lv_profiler_builtin_private.h>
#endif

namespace mishmesh {
namespace touch {

static lgfx::LGFX_Device* s_dev = nullptr;
static lv_display_t* s_disp = nullptr;
static int s_w = 0, s_h = 0;
// As passed to lvPortBegin, i.e. rotation 0.
static int s_baseW = 0, s_baseH = 0;
static int s_rotation = 0;
static void* s_frameBuf = nullptr;
static size_t s_frameBytes = 0;
static bool s_active = true;
static bool s_waitLift = false;
static int s_dirtyTop, s_dirtyBottom;
static const uint8_t* s_pushSrc;
static const uint8_t* s_lastFrame = nullptr;
static int s_pushTop, s_pushRows;
static TaskHandle_t s_pushTask = nullptr;
static TaskHandle_t s_waiter = nullptr;
static volatile bool s_pushing = false;
static const int BOUNCE_ROWS = 8;
static const int PIN_LCD_CS = 46;
static uint8_t* s_bounce[2];
static size_t s_bounceBytes = 0;
// Rows per band, so a band of the current width fills a bounce buffer.
static int s_bandRows = BOUNCE_ROWS;
static lgfx::IBus* s_bus = nullptr;

#ifdef MISHMESH_FRAME_PROFILE
static uint32_t s_statsAt = 0, s_frames = 0, s_pushSum = 0, s_pushMax = 0;
static uint32_t s_refrStart = 0, s_bigFrames = 0, s_bigRenderUs = 0;
static void refrStartCb(lv_event_t*) { s_refrStart = micros(); }
static uint32_t s_renderStart = 0, s_prepSum = 0, s_renderSum = 0, s_phaseFrames = 0;
static void renderStartCb(lv_event_t*) { s_renderStart = micros(); s_prepSum += s_renderStart - s_refrStart; }
static void renderReadyCb(lv_event_t*) { s_renderSum += micros() - s_renderStart; s_phaseFrames++; }
#endif

// Copies a band from PSRAM into internal RAM, then starts its DMA and copies
// the next band while that one drains (DMA straight from PSRAM garbles).
// Every band is its own window: the panel restarts at the window origin on
// each RAMWR. Runs in a task on the UI core, above the loop task, so a frame
// is sent before rendering resumes; pushing from the other core corrupts
// frames.
static void sendFrame(const uint8_t* src, int y, int rows) {
  s_dev->startWrite();
  bool inFlight = false;
  int b = 0;
  while (rows > 0) {
    int n = rows < s_bandRows ? rows : s_bandRows;
    uint32_t len = (uint32_t)n * s_w * 2;
    memcpy(s_bounce[b], src, len);
    if (inFlight) {
      s_bus->wait();
      lgfx::gpio_hi(PIN_LCD_CS);
    }
    s_dev->getPanel()->setWindow(0, y, s_w - 1, y + n - 1);
    lgfx::gpio_lo(PIN_LCD_CS);
    s_bus->writeCommand(0x32, 8);
    s_bus->writeCommand(0x00, 8);
    s_bus->writeCommand(0x2C, 8);
    s_bus->writeCommand(0x00, 8);
    s_bus->wait();
    s_bus->writeBytes(s_bounce[b], len, true, true);
    inFlight = true;
    b ^= 1;
    src += len;
    y += n;
    rows -= n;
  }
  if (inFlight) {
    s_bus->wait();
    lgfx::gpio_hi(PIN_LCD_CS);
  }
  s_dev->endWrite();
}

static void pushTask(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
#ifdef MISHMESH_FRAME_PROFILE
    uint32_t t0 = micros();
#endif
    sendFrame(s_pushSrc, s_pushTop, s_pushRows);
#ifdef MISHMESH_FRAME_PROFILE
    uint32_t dt = micros() - t0;
    s_pushSum += dt;
    if (dt > s_pushMax) s_pushMax = dt;
#endif
    s_pushing = false;
    lv_display_flush_ready(s_disp);
    if (s_waiter != nullptr) xTaskNotifyGive(s_waiter);
  }
}

static void flushWaitCb(lv_display_t*) {
  s_waiter = xTaskGetCurrentTaskHandle();
  while (s_pushing) ulTaskNotifyTake(pdTRUE, 1);
  s_waiter = nullptr;
}

static void markDirty(const lv_area_t& a) {
  if (a.y1 < s_dirtyTop) s_dirtyTop = a.y1;
  if (a.y2 > s_dirtyBottom) s_dirtyBottom = a.y2;
}

// Direct mode: px is the whole frame. Once LVGL has finished a frame, the
// rows it touched are sent in full-width bands.
static void flushCb(lv_display_t* disp, const lv_area_t* a, uint8_t* px) {
  markDirty(*a);
  if (!lv_display_flush_is_last(disp)) {
    lv_display_flush_ready(disp);
    return;
  }
  s_pushTop = s_dirtyTop;
  s_pushRows = s_dirtyBottom - s_dirtyTop + 1;
  s_pushSrc = px + s_dirtyTop * s_w * 2;
  s_lastFrame = px;
  s_dirtyTop = s_h;
  s_dirtyBottom = -1;
#ifdef MISHMESH_FRAME_PROFILE
  s_frames++;
  if (s_pushRows >= s_h - 40) { s_bigFrames++; s_bigRenderUs += micros() - s_refrStart; }
#endif
  s_pushing = true;
  xTaskNotifyGive(s_pushTask);
}

void lvPortMoveRows(const lv_area_t& a, int dy) {
  flushWaitCb(s_disp);
  size_t stride = (size_t)s_w * 2, bytes = (size_t)lv_area_get_width(&a) * 2;
  uint8_t* base = (uint8_t*)s_frameBuf + a.x1 * 2;
  if (dy < 0) {
    for (int y = a.y1; y <= a.y2 + dy; y++) memcpy(base + y * stride, base + (y - dy) * stride, bytes);
  } else {
    for (int y = a.y2; y >= a.y1 + dy; y--) memcpy(base + y * stride, base + (y - dy) * stride, bytes);
  }
  markDirty(a);
}

void lvPortMoveColumns(const lv_area_t& a, int dx) {
  flushWaitCb(s_disp);
  int from = a.x1, to = a.x1, n = lv_area_get_width(&a);
  if (dx < 0) from -= dx, n += dx;
  else to += dx, n -= dx;
  if (n > 0)
    for (int y = a.y1; y <= a.y2; y++) {
      uint8_t* row = (uint8_t*)s_frameBuf + (size_t)y * s_w * 2;
      memmove(row + to * 2, row + from * 2, (size_t)n * 2);
    }
  markDirty(a);
}

void lvPortCopy(const lv_area_t& a, const uint8_t* picture, size_t stride, int x) {
  flushWaitCb(s_disp);
  size_t bytes = (size_t)lv_area_get_width(&a) * 2;
  for (int y = a.y1; y <= a.y2; y++)
    memcpy((uint8_t*)s_frameBuf + ((size_t)y * s_w + a.x1) * 2, picture + y * stride + (a.x1 - x) * 2, bytes);
  markDirty(a);
}

#ifdef MISHMESH_FRAME_PROFILE
static uint32_t s_touchSum = 0, s_touchMax = 0, s_touchReads = 0;
#endif

bool lvPortReadTouch(int& x, int& y) {
  lgfx::touch_point_t tp;
#ifdef MISHMESH_FRAME_PROFILE
  uint32_t t0 = micros();
  uint_fast8_t n = s_dev->getTouch(&tp, 1);
  uint32_t dt = micros() - t0;
  s_touchSum += dt; s_touchReads++;
  if (dt > s_touchMax) s_touchMax = dt;
  if (n == 0) return false;
#else
  if (s_dev->getTouch(&tp, 1) == 0) return false;
#endif
  // LovyanGFX already maps raw points through the panel rotation plus the
  // touch offset_rotation, so these are logical for the current rotation.
  // GT911 can report a pixel or two past the edge.
  x = tp.x < 0 ? 0 : tp.x >= s_w ? s_w - 1 : tp.x;
  y = tp.y < 0 ? 0 : tp.y >= s_h ? s_h - 1 : tp.y;
  return true;
}

#ifdef MISHMESH_FRAME_PROFILE
static bool s_fake = false, s_fakeDown = false;
static int s_fakeX = 0, s_fakeY = 0;
void lvPortFakeTouch(bool down, int x, int y) {
  s_fake = true;
  s_fakeDown = down;
  s_fakeX = x;
  s_fakeY = y;
}
#endif

static void touchCb(lv_indev_t*, lv_indev_data_t* data) {
  int x, y;
#ifdef MISHMESH_FRAME_PROFILE
  if (s_fake) {
    data->point.x = s_fakeX;
    data->point.y = s_fakeY;
    data->state = s_fakeDown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (!s_fakeDown) s_fake = false;
    return;
  }
#endif
  bool down = s_active && lvPortReadTouch(x, y);
  if (s_waitLift) {
    if (down) { data->state = LV_INDEV_STATE_RELEASED; return; }
    s_waitLift = false;
  }
  if (down) {
    data->point.x = x;
    data->point.y = y;
    data->state = LV_INDEV_STATE_PRESSED;
  } else {
    data->state = LV_INDEV_STATE_RELEASED;
  }
}

static uint32_t tickCb() { return millis(); }

// One window a row: the panel cannot take a picture in several writes (see
// sendFrame), and there are no bounce buffers yet.
void lvPortSplash(lgfx::LGFX_Device* dev) {
  static const int MAX_W = 320;
  uint8_t row[MAX_W * 2];
  int w = dev->width(), h = dev->height();
  if (w > MAX_W) return;
  int left = (w - SPLASH_W) / 2, top = (h - SPLASH_H) / 2;
  dev->setColorDepth(16);
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) memcpy(row + x * 2, SPLASH_BG, 2);
    int r = y - top;
    if (r >= 0 && r < SPLASH_H) memcpy(row + left * 2, SPLASH_PIXELS + r * SPLASH_W * 2, SPLASH_W * 2);
    dev->pushImage(0, y, w, 1, (const lgfx::swap565_t*)row);
  }
}

bool lvPortBegin(lgfx::LGFX_Device* dev, int w, int h) {
  s_w = s_baseW = w;
  s_h = s_baseH = h;
  s_dirtyTop = h;
  s_dirtyBottom = -1;
  size_t bytes = (size_t)w * h * 2;
  void* b1 = heap_caps_aligned_alloc(64, bytes, MALLOC_CAP_SPIRAM);
  // Sized for the wider side, so a band fits in either orientation.
  int wide = w > h ? w : h;
  s_bounceBytes = (size_t)wide * BOUNCE_ROWS * 2;
  s_bounce[0] = (uint8_t*)heap_caps_malloc(s_bounceBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  s_bounce[1] = (uint8_t*)heap_caps_malloc(s_bounceBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (b1 == nullptr || s_bounce[0] == nullptr || s_bounce[1] == nullptr) return false;
  s_frameBuf = b1;
  s_frameBytes = bytes;
  s_bandRows = (int)(s_bounceBytes / ((size_t)w * 2));

  dev->setColorDepth(16);
  s_bus = dev->getPanel()->getBus();
  lv_init();
  lv_tick_set_cb(tickCb);
#ifdef MISHMESH_LV_PROFILE
  {
    lv_profiler_builtin_uninit();
    lv_profiler_builtin_config_t pc;
    lv_profiler_builtin_config_init(&pc);
    pc.buf_size = LV_PROFILER_BUILTIN_BUF_SIZE;
    pc.tick_per_sec = 1000000;
    pc.tick_get_cb = []() -> uint64_t { return (uint64_t)micros(); };
    pc.flush_cb = [](const char* buf) { Serial.print(buf); };
    lv_profiler_builtin_init(&pc);
  }
#endif
  s_disp = lv_display_create(w, h);
  lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_display_set_flush_cb(s_disp, flushCb);
  lv_display_set_flush_wait_cb(s_disp, flushWaitCb);
  lv_display_set_buffers(s_disp, b1, nullptr, bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
#ifdef MISHMESH_FRAME_PROFILE
  lv_display_add_event_cb(s_disp, refrStartCb, LV_EVENT_REFR_START, nullptr);
  lv_display_add_event_cb(s_disp, renderStartCb, LV_EVENT_RENDER_START, nullptr);
  lv_display_add_event_cb(s_disp, renderReadyCb, LV_EVENT_RENDER_READY, nullptr);
#endif

  screenSlideBegin(s_disp);
  scrollShiftBegin(s_disp);

  lv_indev_t* indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchCb);
  s_dev = dev;
  xTaskCreatePinnedToCore(pushTask, "lvpush", 4096, nullptr, 3, &s_pushTask, 1);
  return true;
}

bool lvPortSetRotation(int quarters) {
  if (s_disp == nullptr || quarters < 0 || quarters > 3) return false;
  if (quarters == s_rotation) return true;
  int w = (quarters & 1) ? s_baseH : s_baseW;
  int h = (quarters & 1) ? s_baseW : s_baseH;
  if ((size_t)w * 2 > s_bounceBytes || (size_t)w * h * 2 > s_frameBytes) return false;
  flushWaitCb(s_disp);
  // The push task only reads s_w and the bands while a frame is in flight,
  // and none is now. MADCTL goes out from this (the UI) core.
  s_dev->setRotation(quarters);
  s_w = w;
  s_h = h;
  s_bandRows = (int)(s_bounceBytes / ((size_t)w * 2));
  s_dirtyTop = h;
  s_dirtyBottom = -1;
  s_lastFrame = nullptr;
  s_rotation = quarters;
  // Hardware rotation: LVGL renders straight into the new shape. Re-setting
  // the same buffer rebuilds its header for the new width and stride.
  lv_display_set_resolution(s_disp, w, h);
  lv_display_set_buffers(s_disp, s_frameBuf, nullptr, s_frameBytes, LV_DISPLAY_RENDER_MODE_DIRECT);
  // A press that started in the old frame would land somewhere else.
  lv_indev_reset(nullptr, nullptr);
  s_waitLift = true;
  lv_obj_invalidate(lv_screen_active());
  return true;
}

#ifdef MISHMESH_FRAME_PROFILE
void lvPortDumpFrame(Print& out) {
  if (s_lastFrame == nullptr) return;
  flushWaitCb(s_disp);
  out.printf("SHOT %d %d\n", s_w, s_h);
  out.write(s_lastFrame, (size_t)s_w * s_h * 2);
  out.print("\nENDSHOT\n");
}
#endif

void lvPortSetActive(bool on) {
  if (!on) {
    flushWaitCb(s_disp);
    // A press in progress would otherwise end as a click on whatever it was
    // over, the moment the panel wakes.
    lv_indev_reset(nullptr, nullptr);
  }
  if (on && !s_active) {
    s_waitLift = true;
    lv_obj_invalidate(lv_screen_active());
  }
  s_active = on;
}

#ifdef MISHMESH_FRAME_PROFILE
static uint32_t s_runStart = 0;
void lvPortStatsReset() {
  s_runStart = millis();
  s_frames = s_pushSum = s_pushMax = s_bigFrames = s_bigRenderUs = 0;
  s_prepSum = s_renderSum = s_phaseFrames = 0;
}
void lvPortStatsPrint(const char* tag) {
  uint32_t ms = millis() - s_runStart;
  Serial.printf("%s frames=%lu ms=%lu fps=%lu full=%lu render_avg=%lu us push_avg=%lu us\n", tag,
                (unsigned long)s_frames, (unsigned long)ms,
                (unsigned long)(ms ? s_frames * 1000 / ms : 0), (unsigned long)s_bigFrames,
                (unsigned long)(s_bigFrames ? s_bigRenderUs / s_bigFrames : 0),
                (unsigned long)(s_frames ? s_pushSum / s_frames : 0));
  Serial.printf("%s phases=%lu prep_avg=%lu us draw_avg=%lu us\n", tag, (unsigned long)s_phaseFrames,
                (unsigned long)(s_phaseFrames ? s_prepSum / s_phaseFrames : 0),
                (unsigned long)(s_phaseFrames ? s_renderSum / s_phaseFrames : 0));
}
#endif

void lvPortLoop() {
  if (s_dev == nullptr) return;
  if (s_active) lv_timer_handler();
#ifdef MISHMESH_FRAME_PROFILE
  uint32_t now = millis();
  if (now - s_statsAt >= 1000) {
    lv_mem_monitor_t mon;
    lv_mem_monitor(&mon);
    Serial.printf("TOUCH reads=%lu avg=%lu max=%lu us\n", (unsigned long)s_touchReads,
                  (unsigned long)(s_touchReads ? s_touchSum / s_touchReads : 0), (unsigned long)s_touchMax);
    s_touchSum = s_touchMax = s_touchReads = 0;
    Serial.printf("LV fps=%lu full=%lu render_ms=%lu push_avg=%lu max=%lu us mem_free=%u heap_int=%u\n",
                  (unsigned long)s_frames, (unsigned long)s_bigFrames,
                  (unsigned long)(s_bigFrames ? s_bigRenderUs / s_bigFrames / 1000 : 0),
                  (unsigned long)(s_frames ? s_pushSum / s_frames : 0), (unsigned long)s_pushMax,
                  (unsigned)mon.free_size, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    s_statsAt = now;
    s_frames = s_pushSum = s_pushMax = s_bigFrames = s_bigRenderUs = 0;
  }
#endif
}

}  // namespace touch
}  // namespace mishmesh

#endif
