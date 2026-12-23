#ifdef MISHMESH_TOUCH_UI

#include "ClockSettingsScreen.h"
#include "ClockTabs.h"
#include "Ui.h"
#include <mishmesh/core/ClockText.h>
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const char* const AMPM[] = {"AM", "PM"};

void AlarmTab::build(lv_obj_t* body) {
  // The display digits, suffix and switch need ~240 px; portrait has 216.
  bool tall = portrait();
  lv_obj_t* c = tappableCard(body, edit, this);
  lv_obj_set_size(c, LV_PCT(100), 100);
  lv_obj_set_style_pad_hor(c, theme::space(tall ? 4 : 6), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* left = box(c);
  lv_obj_set_height(left, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(left, 1);
  lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(left, theme::space(1), 0);
  lv_obj_t* time = box(left);
  lv_obj_set_size(time, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(time, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(time, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(time, theme::space(2), 0);
  _big = label(time, tall ? Type::Numeral : Type::Display, Token::Text, "");
  _suffix = label(time, Type::Title, Token::TextDim, "");
  lv_obj_set_style_pad_bottom(_suffix, theme::space(tall ? 1 : 3), 0);
  _caption = label(left, Type::Small, Token::Accent, "");
  _switch = lv_switch_create(c);
  lv_obj_set_size(_switch, 52, 30);
  lv_obj_set_state(_switch, LV_STATE_CHECKED, clockService().alarmEnabled());
  lv_obj_add_event_cb(_switch, switched, LV_EVENT_VALUE_CHANGED, this);

  lv_obj_t* list = box(body);
  lv_obj_set_size(list, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  _soundRow = settingsRow(list, "Alarm sound", soundClicked, this, true);
  _volumeRow = settingsRow(list, "Alarm volume", volumeClicked, this, true);
}

void AlarmTab::update(uint32_t) {
  ClockService& s = clockService();
  LocalTime lt{};
  lt.hour = s.alarmHour();
  lt.minute = s.alarmMinute();
  char digits[12];
  const char* suffix;
  splitClock(lt, digits, sizeof(digits), suffix);
  setText(_big, digits);
  setText(_suffix, suffix);

  char buf[28] = "";
  if (_app != nullptr) formatAlarmStatus(buf, sizeof(buf), _app->epochSeconds(), _app->tzOffsetMinutes());
  setText(_caption, buf[0] ? buf : "Off");
  setColor(_caption, s.alarmEnabled() ? Token::Accent : Token::TextDim);
  lv_obj_set_state(_switch, LV_STATE_CHECKED, s.alarmEnabled());
  setText(rowValue(_soundRow), sound::clockToneName(s.alarmToneIdx()));
  setText(rowValue(_volumeRow), ringVolumeName(s.alarmVolume()));
}

void AlarmTab::set(int hour, int minute, bool on) {
  clockService().setAlarm((uint8_t)hour, (uint8_t)minute, on, _app ? _app->epochSeconds() : 0,
                          _app ? _app->tzOffsetMinutes() : 0);
}

void AlarmTab::edit(lv_event_t* e) {
  AlarmTab* self = (AlarmTab*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  int h = s.alarmHour();
  if (self->fmt12h()) {
    Nav::WheelColumn cols[] = {
      {1, 12, hour12((uint8_t)h), nullptr, nullptr, false},
      {0, 59, s.alarmMinute(), nullptr, nullptr, true},
      {0, 1, (int16_t)(h >= 12), nullptr, AMPM, false},
    };
    self->_nav->openWheel("Alarm time", cols, 3, picked, self);
  } else {
    Nav::WheelColumn cols[] = {
      {0, 23, (int16_t)h, nullptr, nullptr, true},
      {0, 59, s.alarmMinute(), nullptr, nullptr, true},
    };
    self->_nav->openWheel("Alarm time", cols, 2, picked, self);
  }
}

// Saving a time turns the alarm on, as in mono.
void AlarmTab::picked(void* ctx, const int16_t* v) {
  AlarmTab* self = (AlarmTab*)ctx;
  self->set(self->fmt12h() ? hour24((uint8_t)v[0], v[2] != 0) : v[0], v[1], true);
}

void AlarmTab::switched(lv_event_t* e) {
  AlarmTab* self = (AlarmTab*)lv_event_get_user_data(e);
  ClockService& s = clockService();
  self->set(s.alarmHour(), s.alarmMinute(), lv_obj_has_state((lv_obj_t*)lv_event_get_target(e), LV_STATE_CHECKED));
  self->_host->refresh();
}

void AlarmTab::soundClicked(lv_event_t* e) {
  AlarmTab* self = (AlarmTab*)lv_event_get_user_data(e);
  openClockToneSheet(self->_nav, self->_sound, true, changed, self);
}

void AlarmTab::volumeClicked(lv_event_t* e) {
  AlarmTab* self = (AlarmTab*)lv_event_get_user_data(e);
  openRingVolumeSheet(self->_nav, self->_sound, true, changed, self);
}

void AlarmTab::changed(void* ctx) { ((AlarmTab*)ctx)->_host->refresh(); }

}  // namespace touch
}  // namespace mishmesh

#endif
