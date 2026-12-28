#pragma once

#ifdef MISHMESH_TOUCH_UI

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The start-up picture, straight to the panel. Needs none of lvPortBegin.
void lvPortSplash(lgfx::LGFX_Device* dev);

// Frames go out in full-width bands, each its own window and one unconverted
// write: the NV3031B driver restarts at the window origin on every chunk, so
// a write split across chunks overlaps itself.
bool lvPortBegin(lgfx::LGFX_Device* dev, int w, int h);
void lvPortLoop();
// A finger already down at resume is ignored until it lifts. Pausing waits
// for the frame in flight, so the panel can be put to sleep right after.
void lvPortSetActive(bool on);
// Moves the pixels in a by dy rows, inside a. For use as rendering starts.
void lvPortMoveRows(const lv_area_t& a, int dy);
void lvPortMoveColumns(const lv_area_t& a, int dx);
// Fills a from a screen-sized picture whose left edge is at x.
void lvPortCopy(const lv_area_t& a, const uint8_t* picture, size_t stride, int x);
bool lvPortReadTouch(int& x, int& y);
// 0 = landscape as mounted, 1..3 quarter turns from it. Reuses the buffers
// from lvPortBegin; false leaves the rotation as it was. The caller rebuilds
// its screens for the new size.
bool lvPortSetRotation(int quarters);
#ifdef MISHMESH_FRAME_PROFILE
// Dev builds only: the last frame sent, as "SHOT <w> <h>\n" plus big-endian
// RGB565, for the host screenshot tool.
void lvPortDumpFrame(Print& out);
void lvPortStatsReset();
// Replaces the touch panel with a scripted finger until released.
void lvPortFakeTouch(bool down, int x, int y);
void lvPortStatsPrint(const char* tag);
#endif

}  // namespace touch
}  // namespace mishmesh

#endif
