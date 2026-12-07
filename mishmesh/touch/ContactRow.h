#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include <mishmesh/core/ContactsService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

theme::Icon contactIcon(uint8_t type);
// Initials for a person, the kind's icon for everything else.
void setContactAvatar(lv_obj_t* avatar, const ContactView& v);

// The row every list of nodes uses: avatar, name over a dim detail line, and
// a short note at the right end. Size it like any listRow.
lv_obj_t* contactRow(lv_obj_t* parent);
void fillContactRow(lv_obj_t* row, const ContactView& v, const char* detail, const char* note = "",
                    bool star = false);

}  // namespace touch
}  // namespace mishmesh

#endif
