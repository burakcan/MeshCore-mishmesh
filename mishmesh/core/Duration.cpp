#include <mishmesh/core/Duration.h>
#include <stdio.h>

namespace mishmesh {

void formatDuration(char* out, size_t cap, uint32_t secs) {
  if (secs < 60u) snprintf(out, cap, "%us", (unsigned)secs);
  else if (secs < 3600u) snprintf(out, cap, "%um", (unsigned)(secs / 60u));
  else if (secs >= 4 * 86400u) snprintf(out, cap, "%ud%uh", (unsigned)(secs / 86400u), (unsigned)(secs / 3600u % 24u));
  else snprintf(out, cap, "%uh%um", (unsigned)(secs / 3600u), (unsigned)(secs / 60u % 60u));
}

}  // namespace mishmesh
