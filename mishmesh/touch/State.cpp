#ifdef MISHMESH_TOUCH_UI

#include "State.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/BatteryLevel.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/TimeFormat.h>

namespace mishmesh {
namespace touch {
namespace state {

static const int MAX_INDICATORS = 8;
static const int PREVIEW_TEXT = PREVIEW_LEN + 40;

struct Text {
  lv_subject_t* subject;
  char buf[PREVIEW_TEXT];
  char prev[PREVIEW_TEXT];
};

static Text s_clock, s_date, s_battery, s_title, s_preview;
static lv_subject_t* s_messagesChanged = nullptr;
static lv_subject_t* s_contactsChanged = nullptr;
static lv_subject_t* s_unread = nullptr;
static lv_subject_t* s_indicatorsChanged = nullptr;
static IndicatorState s_ind[MAX_INDICATORS];
static int s_indCount = 0;

static void initText(Text& t) {
  t.subject = lv_subject_create(LV_SUBJECT_TYPE_STRING);
  lv_subject_set_string_buffer_static(t.subject, t.buf, t.prev, sizeof(t.buf));
  lv_subject_set_string(t.subject, "");
}

void begin() {
  initText(s_clock);
  initText(s_date);
  initText(s_battery);
  initText(s_title);
  initText(s_preview);
  s_messagesChanged = lv_subject_create(LV_SUBJECT_TYPE_INT);
  s_contactsChanged = lv_subject_create(LV_SUBJECT_TYPE_INT);
  s_unread = lv_subject_create(LV_SUBJECT_TYPE_INT);
  s_indicatorsChanged = lv_subject_create(LV_SUBJECT_TYPE_INT);
}

void update(AppServices* app, MessagesService* messages, ContactsService* contacts, bool muted) {
  if (app == nullptr) return;
  if (contacts != nullptr) lv_subject_set_int(s_contactsChanged, (int32_t)contacts->contactsSeq());
  char buf[PREVIEW_TEXT];
  uint32_t now = app->epochSeconds();
  if (now == 0) {
    lv_subject_set_string(s_clock.subject, "--:--");
    lv_subject_set_string(s_date.subject, "Clock not set");
  } else {
    LocalTime lt = applyTz(now, app->tzOffsetMinutes());
    formatClock(buf, sizeof(buf), lt, app->timeFormat12h());
    lv_subject_set_string(s_clock.subject, buf);
    formatDate(buf, sizeof(buf), lt, (DateFormat)app->dateFormat());
    lv_subject_set_string(s_date.subject, buf);
  }
  lv_subject_snprintf(s_battery.subject, "%d%%", batteryPercent(app->batteryMillivolts()));

  IndicatorState ind[MAX_INDICATORS];
  int n = collectIndicators(app, muted, clockService(), ind, MAX_INDICATORS);
  if (n != s_indCount || memcmp(ind, s_ind, sizeof(IndicatorState) * n) != 0) {
    memcpy(s_ind, ind, sizeof(IndicatorState) * n);
    s_indCount = n;
    lv_subject_set_int(s_indicatorsChanged, lv_subject_get_int(s_indicatorsChanged) + 1);
  }

  if (messages != nullptr) lv_subject_set_int(s_messagesChanged, (int32_t)messages->seq());
  uint16_t unread = messages ? messages->totalNotifyUnread() : 0;
  lv_subject_set_int(s_unread, unread);
  ChatRow row;
  if (unread == 0 || firstNotifiableUnread(*messages, row) < 0) {
    lv_subject_set_string(s_title.subject, "No unread messages");
    lv_subject_set_string(s_preview.subject, "");
    return;
  }
  lv_subject_snprintf(s_title.subject, "%u unread", (unsigned)unread);
  char preview[PREVIEW_LEN];
  formatMentions(row.preview, preview, sizeof(preview));
  snprintf(buf, sizeof(buf), "%s: %s", row.name, preview);
  lv_subject_set_string(s_preview.subject, buf);
}

lv_subject_t* clock() { return s_clock.subject; }
lv_subject_t* date() { return s_date.subject; }
lv_subject_t* battery() { return s_battery.subject; }
lv_subject_t* unreadCount() { return s_unread; }
lv_subject_t* unreadTitle() { return s_title.subject; }
lv_subject_t* unreadPreview() { return s_preview.subject; }
lv_subject_t* messagesChanged() { return s_messagesChanged; }
lv_subject_t* contactsChanged() { return s_contactsChanged; }
lv_subject_t* indicatorsChanged() { return s_indicatorsChanged; }

int indicators(IndicatorState* out, int cap) {
  int n = s_indCount < cap ? s_indCount : cap;
  memcpy(out, s_ind, sizeof(IndicatorState) * n);
  return n;
}

}  // namespace state
}  // namespace touch
}  // namespace mishmesh

#endif
