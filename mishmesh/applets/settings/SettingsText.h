#pragma once

#include <mishmesh/core/Applet.h>
#include <stdint.h>

namespace mishmesh {

// 0 Gauge, 1 Percent, 2 Voltage.
const char* battModeLabel(int mode);

// "103%  4.01V": calibration trim next to the live voltage.
void battCalLabel(char* out, uint16_t cap, int pct, uint16_t mv);

// 0 = follow the shared sound volume ("System"); 1..3 = fixed level.
const char* ringVolumeName(uint8_t v);

// "1 byte" / "2 byte" / "3 byte" for pathHashMode 0..2; anything else is 1 byte.
const char* pathHashLabel(uint8_t mode);
extern const char* const PATH_HASH_INFO;

static const int SYSSTATS_LINE_LEN  = 40;
static const int SYSSTATS_MAX_LINES = 9;

// Pure formatter: one display line per known metric into `out`, returning the
// count (<= maxLines). Unknown metrics render as "--"; RAM total and the two
// version lines are omitted entirely when unknown.
int formatSystemStats(const SystemStats& s, char out[][SYSSTATS_LINE_LEN], int maxLines);

}  // namespace mishmesh
