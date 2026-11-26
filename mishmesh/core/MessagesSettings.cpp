#include "MessagesSettings.h"
#include <stdio.h>

namespace mishmesh {

const uint8_t REPEAT_EVERY[REPEAT_EVERY_COUNT] = {0, 1, 2, 5, 10, 15, 30};
const uint8_t REPEAT_STOP[REPEAT_STOP_COUNT] = {5, 15, 30, 60, 0};

int repeatOptionIndex(const uint8_t* opts, int n, int mins) {
  for (int i = 0; i < n; i++)
    if (opts[i] == mins) return i;
  return 0;
}

void repeatIntervalLabel(int mins, char* out, uint16_t cap) {
  if (mins <= 0) snprintf(out, cap, "Off");
  else snprintf(out, cap, "%d min", mins);
}

void repeatStopLabel(int mins, char* out, uint16_t cap) {
  if (mins <= 0) snprintf(out, cap, "Never");
  else if (mins == 60) snprintf(out, cap, "1 hour");
  else snprintf(out, cap, "%d min", mins);
}

}  // namespace mishmesh
