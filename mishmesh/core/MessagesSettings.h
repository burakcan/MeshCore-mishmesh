#pragma once

#include <stdint.h>

namespace mishmesh {

// Repeat-alert choices for unread messages, in minutes. Every 0 is off; Stop
// after 0 never gives up.
static const int REPEAT_EVERY_COUNT = 7;
static const int REPEAT_STOP_COUNT = 5;
extern const uint8_t REPEAT_EVERY[REPEAT_EVERY_COUNT];
extern const uint8_t REPEAT_STOP[REPEAT_STOP_COUNT];
int repeatOptionIndex(const uint8_t* opts, int n, int mins);   // 0 when not listed

void repeatIntervalLabel(int mins, char* out, uint16_t cap);   // "Off", "5 min"
void repeatStopLabel(int mins, char* out, uint16_t cap);       // "Never", "1 hour", "15 min"

}  // namespace mishmesh
