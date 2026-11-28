#ifdef MISHMESH_TOUCH_UI

#include "AppCatalog.h"
#include <mishmesh/core/UiPrefs.h>

namespace mishmesh {
namespace touch {
namespace apps {

using theme::Icon;

struct Entry {
  const char* label;
  Icon icon;
  bool available;
};

static const Entry ENTRIES[] = {
  {"Messages", Icon::Chat, true},
  {"Contacts", Icon::Users, true},
  {"Advert", Icon::Radio, false},
  {"Clock", Icon::Clock, true},
  {"Airtime", Icon::Activity, false},
  {"2048", Icon::Gamepad, true},
  {"Settings", Icon::Settings, true},
  {"About", Icon::Info, false},
};
static_assert(sizeof(ENTRIES) / sizeof(ENTRIES[0]) == (int)App::About + 1, "one entry per App");
static_assert(UiPrefs::TOUCH_APP_COUNT == (int)App::About + 1, "UiPrefs::TOUCH_APP_COUNT must track apps::App");

static const Entry* entry(App a) {
  int i = (int)a;
  return i >= 0 && i < UiPrefs::TOUCH_APP_COUNT ? &ENTRIES[i] : nullptr;
}

const char* label(App a) {
  const Entry* e = entry(a);
  return e ? e->label : "";
}

Icon icon(App a) {
  const Entry* e = entry(a);
  return e ? e->icon : Icon::Grid;
}

bool available(App a) {
  const Entry* e = entry(a);
  return e && e->available;
}

}  // namespace apps
}  // namespace touch
}  // namespace mishmesh

#endif
