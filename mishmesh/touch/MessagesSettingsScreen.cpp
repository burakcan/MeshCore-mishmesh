#ifdef MISHMESH_TOUCH_UI

#include "MessagesSettingsScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <mishmesh/core/MessagesSettings.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/SoundChoices.h>

namespace mishmesh {
namespace touch {

using theme::Token;

// Which config flag a switch row drives, kept in the switch's user data.
enum Flag : uint8_t { AutoRetry, AutoResetPath, WakeOnMessage, OpenAtUnread };

static bool flag(const MessagesConfig& c, int f) {
  switch (f) {
    case AutoRetry: return c.autoRetry;
    case AutoResetPath: return c.autoResetPath;
    case WakeOnMessage: return c.wakeOnMessage;
    default: return c.openAtUnread;
  }
}

static lv_obj_t* flagRow(lv_obj_t* list, const char* text, const MessagesConfig& c, Flag f, void* ctx,
                         lv_event_cb_t cb) {
  lv_obj_t* sw = switchRow(list, text, flag(c, f), cb, ctx);
  lv_obj_set_user_data(sw, (void*)(intptr_t)f);
  return sw;
}

static lv_obj_t* pickRow(lv_obj_t* list, const char* text, int what, lv_event_cb_t cb, void* ctx) {
  lv_obj_t* r = settingsRow(list, text, cb, ctx, true);
  lv_obj_set_user_data(r, (void*)(intptr_t)what);
  return r;
}

lv_obj_t* MessagesSettingsScreen::build(MessagesService* svc, AppServices* app, sound::SoundEngine* snd, Nav* nav) {
  _svc = svc;
  _app = app;
  _snd = snd;
  _nav = nav;
  MessagesConfig c = svc ? svc->getMessagesConfig() : MessagesConfig();

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Messages settings", backClicked, this);
  lv_obj_t* list = settingsList(scr);

  flagRow(list, "Auto retry DMs", c, AutoRetry, this, toggled);
  flagRow(list, "Auto reset DM paths", c, AutoResetPath, this, toggled);
  _acks = pickRow(list, "Direct msg acks", Acks, rowClicked, this);

  groupGap(list);
  flagRow(list, "Wake screen on message", c, WakeOnMessage, this, toggled);
  flagRow(list, "Open at unread", c, OpenAtUnread, this, toggled);
  _every = pickRow(list, "Repeat alert every", Every, rowClicked, this);
  _stop = pickRow(list, "Stop repeating after", Stop, rowClicked, this);
  _channelTone = pickRow(list, "Channel sound", ChannelTone, rowClicked, this);
  _directTone = pickRow(list, "Direct sound", DirectTone, rowClicked, this);

  groupGap(list);
  char count[8];
  snprintf(count, sizeof(count), "%d", quickReplyStore().count());
  setText(rowValue(settingsRow(list, "Quick replies", quickClicked, this, true)), count);

  groupGap(list);
  _unread = settingsRow(list, "Mark all as read", allReadClicked, this);
  refresh();
  return scr;
}

void MessagesSettingsScreen::refresh() {
  if (_svc == nullptr) return;
  MessagesConfig c = _svc->getMessagesConfig();
  char buf[12];
  snprintf(buf, sizeof(buf), "%u", (unsigned)c.directAcks);
  setText(rowValue(_acks), buf);
  repeatIntervalLabel(c.repeatMins, buf, sizeof(buf));
  setText(rowValue(_every), buf);
  repeatStopLabel(c.repeatStopMins, buf, sizeof(buf));
  setText(rowValue(_stop), buf);
  snprintf(buf, sizeof(buf), "%u", (unsigned)_svc->totalUnread());
  setText(rowValue(_unread), buf);
  if (_app) {
    setText(rowValue(_channelTone),
            sound::notifyToneEncodedName(_app->notifyTone(true), false, sound::notifyTypeDefault(true)));
    setText(rowValue(_directTone),
            sound::notifyToneEncodedName(_app->notifyTone(false), false, sound::notifyTypeDefault(false)));
  }
}

void MessagesSettingsScreen::backClicked(lv_event_t* e) {
  ((MessagesSettingsScreen*)lv_event_get_user_data(e))->_nav->back();
}

void MessagesSettingsScreen::toggled(lv_event_t* e) {
  MessagesSettingsScreen* self = (MessagesSettingsScreen*)lv_event_get_user_data(e);
  lv_obj_t* sw = (lv_obj_t*)lv_event_get_target(e);
  if (self->_svc == nullptr) return;
  MessagesConfig c = self->_svc->getMessagesConfig();
  bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
  switch ((int)(intptr_t)lv_obj_get_user_data(sw)) {
    case AutoRetry: c.autoRetry = on; break;
    case AutoResetPath: c.autoResetPath = on; break;
    case WakeOnMessage: c.wakeOnMessage = on; break;
    default: c.openAtUnread = on; break;
  }
  self->_svc->setMessagesConfig(c);
}

void MessagesSettingsScreen::rowClicked(lv_event_t* e) {
  MessagesSettingsScreen* self = (MessagesSettingsScreen*)lv_event_get_user_data(e);
  self->pick((Pick)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)));
}

void MessagesSettingsScreen::pick(Pick what) {
  if (_svc == nullptr) return;
  MessagesConfig c = _svc->getMessagesConfig();
  _picking = what;
  int n = 0, checked = -1;
  switch (what) {
    case Acks:
      _rows[n++] = "1";
      _rows[n++] = "2";
      checked = c.directAcks - 1;
      break;
    case Every:
      for (; n < REPEAT_EVERY_COUNT; n++) {
        repeatIntervalLabel(REPEAT_EVERY[n], _labels[n], sizeof(_labels[n]));
        _rows[n] = _labels[n];
      }
      checked = repeatOptionIndex(REPEAT_EVERY, REPEAT_EVERY_COUNT, c.repeatMins);
      break;
    case Stop:
      for (; n < REPEAT_STOP_COUNT; n++) {
        repeatStopLabel(REPEAT_STOP[n], _labels[n], sizeof(_labels[n]));
        _rows[n] = _labels[n];
      }
      checked = repeatOptionIndex(REPEAT_STOP, REPEAT_STOP_COUNT, c.repeatStopMins);
      break;
    default: {
      SoundChoices s(SoundChoices::Global, what == ChannelTone);
      for (; n < s.count() && n < MAX_ROWS; n++) _rows[n] = s.label(n);
      checked = _app ? s.rowOf(_app->notifyTone(what == ChannelTone)) : -1;
      break;
    }
  }
  _nav->openSheet(_rows, n, picked, this, checked);
}

void MessagesSettingsScreen::picked(void* ctx, int row) {
  MessagesSettingsScreen* self = (MessagesSettingsScreen*)ctx;
  MessagesConfig c = self->_svc->getMessagesConfig();
  switch (self->_picking) {
    case Acks: c.directAcks = (uint8_t)(row + 1); break;
    case Every: c.repeatMins = REPEAT_EVERY[row]; break;
    case Stop: c.repeatStopMins = REPEAT_STOP[row]; break;
    default: {
      bool channel = self->_picking == ChannelTone;
      uint8_t e = SoundChoices(SoundChoices::Global, channel).encodedAt(row);
      if (self->_app) self->_app->setNotifyTone(channel, e);
      sound::SoundId id;
      if (self->_snd && sound::resolveNotifyTone(0, e, sound::notifyTypeDefault(channel), id)) self->_snd->play(id);
      self->refresh();
      return;
    }
  }
  self->_svc->setMessagesConfig(c);
  self->refresh();
}

void MessagesSettingsScreen::quickClicked(lv_event_t* e) {
  ((MessagesSettingsScreen*)lv_event_get_user_data(e))->_nav->openQuickReplies();
}

void MessagesSettingsScreen::allReadClicked(lv_event_t* e) {
  MessagesSettingsScreen* self = (MessagesSettingsScreen*)lv_event_get_user_data(e);
  if (self->_svc == nullptr) return;
  self->_svc->markAllRead();
  self->refresh();
  self->_nav->changed();
}

}  // namespace touch
}  // namespace mishmesh

#endif
