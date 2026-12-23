#ifdef MISHMESH_TOUCH_UI

#include "ChatSettingsScreen.h"
#include "Ui.h"
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ChatSettings.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int REGION_MAX = 30;

lv_obj_t* ChatSettingsScreen::build(MessagesService* svc, AppServices* app, sound::SoundEngine* snd, Nav* nav,
                                    const ConvoKey& key) {
  _svc = svc;
  _app = app;
  _snd = snd;
  _nav = nav;
  _key = key;
  _channel = key.type == 1;

  ChatRow row;
  bool found = svc != nullptr && findChat(*svc, key, row);
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, found ? row.name : "Chat settings", backClicked, this);
  lv_obj_t* list = settingsList(scr);

  _level = settingsRow(list, "Level", levelClicked, this, true);
  _sound = settingsRow(list, "Sound", soundClicked, this, true);
  _wake = settingsRow(list, "Screen wake", wakeClicked, this, true);

  groupGap(list);
  // Region, Share, Clear, Mark unread and Delete in the shared order; the
  // notification rows above stand in for its Notifications entry.
  ChatActions actions(_channel);
  for (int i = 0; i < actions.count(); i++) {
    switch (actions.at(i)) {
      case ChatActions::Region: {
        lv_obj_t* r = settingsRow(list, actions.label(i), regionClicked, this, true);
        char region[REGION_MAX + 1];
        setText(rowValue(r), svc && svc->region(key, region, sizeof(region)) > 0 ? region : "None");
        break;
      }
      case ChatActions::Share: settingsRow(list, actions.label(i), shareClicked, this, true); break;
      case ChatActions::Clear:
        setColor(lv_obj_get_child(settingsRow(list, actions.label(i), clearClicked, this), 0), Token::Danger);
        break;
      case ChatActions::MarkUnread: settingsRow(list, actions.label(i), markUnreadClicked, this); break;
      case ChatActions::Delete: {
        lv_obj_t* r = settingsRow(list, actions.label(i), deleteClicked, this);
        setColor(lv_obj_get_child(r, 0), Token::Danger);
        break;
      }
      default: break;
    }
  }
  refresh();
  return scr;
}

void ChatSettingsScreen::refresh() {
  if (_svc == nullptr) return;
  setText(rowValue(_level), notifyLevelLabel(_svc->notifyLevel(_key)));
  setText(rowValue(_sound),
          sound::notifyToneEncodedName(_svc->chatSound(_key), true, sound::notifyTypeDefault(_channel)));
  setText(rowValue(_wake), wakeOverrideLabel(_svc->chatWake(_key)));
}

void ChatSettingsScreen::backClicked(lv_event_t* e) { ((ChatSettingsScreen*)lv_event_get_user_data(e))->_nav->back(); }

void ChatSettingsScreen::levelClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  int n = notifyLevelCount(self->_channel);
  for (int i = 0; i < n; i++) self->_rows[i] = notifyLevelLabel(notifyLevelAt(self->_channel, i));
  self->_nav->openSheet(self->_rows, n, levelPicked, self,
                        notifyLevelRow(self->_channel, self->_svc->notifyLevel(self->_key)));
}

void ChatSettingsScreen::levelPicked(void* ctx, int row) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  self->_svc->setNotifyLevel(self->_key, notifyLevelAt(self->_channel, row));
  self->refresh();
}

void ChatSettingsScreen::soundClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  SoundChoices s = self->sounds();
  int n = s.count() < MAX_ROWS ? s.count() : MAX_ROWS;
  for (int i = 0; i < n; i++) self->_rows[i] = s.label(i);
  self->_nav->openSheet(self->_rows, n, soundPicked, self, s.rowOf(self->_svc->chatSound(self->_key)));
}

// Picking plays the tone as it will sound: Default resolves to this chat
// type's tone.
void ChatSettingsScreen::soundPicked(void* ctx, int row) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  uint8_t e = self->sounds().encodedAt(row);
  self->_svc->setChatSound(self->_key, e);
  self->refresh();
  sound::SoundId id;
  uint8_t typeTone = self->_app ? self->_app->notifyTone(self->_channel) : 0;
  if (self->_snd && sound::resolveNotifyTone(e, typeTone, sound::notifyTypeDefault(self->_channel), id))
    self->_snd->play(id);
}

void ChatSettingsScreen::wakeClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  for (int i = 0; i < WAKE_OVERRIDE_COUNT; i++) self->_rows[i] = wakeOverrideLabel(wakeOverrideAt(i));
  self->_nav->openSheet(self->_rows, WAKE_OVERRIDE_COUNT, wakePicked, self, (int)self->_svc->chatWake(self->_key));
}

void ChatSettingsScreen::wakePicked(void* ctx, int row) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  self->_svc->setChatWake(self->_key, wakeOverrideAt(row));
  self->refresh();
}

void ChatSettingsScreen::regionClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  char region[REGION_MAX + 1] = "";
  self->_svc->region(self->_key, region, sizeof(region));
  self->_nav->openTextEntry("Region", region, REGION_MAX, regionDone, self);
}

bool ChatSettingsScreen::regionDone(void* ctx, const char* text) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  self->_svc->setRegion(self->_key, text);
  return true;
}

void ChatSettingsScreen::shareClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  self->_nav->openShare(self->_key);
}

// Leaving closes the thread first, so the chat is no longer the open one when
// it is marked; otherwise opening it would clear the mark again.
void ChatSettingsScreen::markUnreadClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  ConvoKey key = self->_key;
  MessagesService* svc = self->_svc;
  Nav* nav = self->_nav;
  nav->back(2);
  svc->markUnread(key);
  nav->changed();
}

void ChatSettingsScreen::clearClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  self->_nav->confirm("Clear this chat?", "Its messages are removed from this device.", "Clear", clearConfirmed, self);
}

void ChatSettingsScreen::clearConfirmed(void* ctx) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  self->_svc->clearConvo(self->_key);
  self->_nav->changed();
  self->_nav->back();
}

void ChatSettingsScreen::deleteClicked(lv_event_t* e) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)lv_event_get_user_data(e);
  self->_nav->confirm("Delete this chat?", "The chat and its messages are removed.", "Delete", deleteConfirmed, self);
}

// The thread closes before the chat goes, so it never touches a deleted chat.
void ChatSettingsScreen::deleteConfirmed(void* ctx) {
  ChatSettingsScreen* self = (ChatSettingsScreen*)ctx;
  ConvoKey key = self->_key;
  MessagesService* svc = self->_svc;
  Nav* nav = self->_nav;
  nav->back(2);
  svc->deleteConvo(key);
  nav->changed();
}

}  // namespace touch
}  // namespace mishmesh

#endif
