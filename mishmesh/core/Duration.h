#pragma once

#include <stddef.h>
#include <stdint.h>

namespace mishmesh {

// "12s" under a minute, "5m" under an hour, "1h2m", then "12d5h" from four days.
void formatDuration(char* out, size_t cap, uint32_t secs);

}  // namespace mishmesh
