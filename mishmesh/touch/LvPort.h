#pragma once

#ifdef MISHMESH_TOUCH_UI

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

namespace mishmesh {
namespace touch {

// Frames go out in full-width bands, each its own window and one unconverted
// write: the NV3031B driver restarts at the window origin on every chunk, so
// a write split across chunks overlaps itself.
bool lvPortBegin(lgfx::LGFX_Device* dev, int w, int h);
void lvPortLoop();
// A finger already down at resume is ignored until it lifts. Pausing waits
// for the frame in flight, so the panel can be put to sleep right after.
void lvPortSetActive(bool on);
bool lvPortReadTouch(int& x, int& y);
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
