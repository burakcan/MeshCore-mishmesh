#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/StatusIndicators.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {
namespace state {

// App state as LVGL subjects. The shell refreshes them; screens bind labels
// and observers to them and never poll. A subject only notifies when its
// value changes, so an unchanged second redraws nothing.
void begin();
// Reads clock, battery, unread and status from the app.
void update(AppServices* app, MessagesService* messages, bool muted);

lv_subject_t* clock();          // "14:38" or "--:--"
lv_subject_t* date();
lv_subject_t* battery();        // "97%"
lv_subject_t* unreadTitle();    // "3 unread" / "No unread messages"
lv_subject_t* unreadPreview();  // "Name: text", mentions shown as @name
// Follows MessagesService::seq(): any chat list change.
lv_subject_t* messagesChanged();
// Changes whenever the status bar icons do; read them with indicators().
lv_subject_t* indicatorsChanged();
int indicators(IndicatorState* out, int cap);

}  // namespace state
}  // namespace touch
}  // namespace mishmesh

#endif
