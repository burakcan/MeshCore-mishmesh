#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include <stdint.h>

namespace mishmesh {
namespace touch {
namespace apps {

// The mono app menu's order. Values are persisted in UiPrefs (shortcuts), so
// they must not be reordered.
enum class App : uint8_t { Messages, Contacts, Advert, Clock, Airtime, Game2048, Settings, About };

const char* label(App a);
// Always one of the 32 px atlas glyphs, so it can be drawn at that size.
theme::Icon icon(App a);
// Apps the touch UI can open; the rest are left out.
bool available(App a);

}  // namespace apps
}  // namespace touch
}  // namespace mishmesh

#endif
