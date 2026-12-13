#ifdef MISHMESH_TOUCH_UI

#include "JoinChannelScreen.h"
#include "NewChatFlow.h"
#include "Ui.h"
#include <mishmesh/core/StrUtil.h>

namespace mishmesh {
namespace touch {

void JoinChannelScreen::begin() { _name[0] = _key[0] = '\0'; }

lv_obj_t* JoinChannelScreen::build(MessagesService* svc, Nav* nav) {
  _svc = svc;
  lv_obj_t* scr = open(nav, "Join channel");
  lv_obj_t* list = settingsList(scr);
  setText(rowValue(row(list, "Name", Name, true)), _name);
  // Enough of the key to recognize it; all of it would push the label out.
  char shown[12] = "";
  if (_key[0] != '\0') {
    copyStr(shown, 9, _key);
    if (_key[8] != '\0') lv_strcat(shown, "...");
  }
  setText(rowValue(row(list, "Key", Key, true)), shown);
  groupGap(list);
  lv_obj_t* join = accentButton(list, "Join", nullptr, nullptr);
  lv_obj_set_size(join, LV_PCT(100), theme::ROW_H);
  if (_name[0] != '\0' && _key[0] != '\0') lv_obj_remove_state(join, LV_STATE_DISABLED);
  onTap(join, Join);
  return scr;
}

void JoinChannelScreen::tapped(int id) {
  if (id == Name) _nav->openTextEntry("Channel name", _name, CHANNEL_NAME_MAX, nameDone, this);
  else if (id == Key) _nav->openTextEntry("Key (32 hex digits)", _key, CHANNEL_KEY_HEX, keyDone, this);
  else if (reportJoin(_nav, _svc->joinPrivateChannel(_name, _key), "Joined", _name)) _nav->back();
}

bool JoinChannelScreen::nameDone(void* ctx, const char* text) {
  JoinChannelScreen* self = (JoinChannelScreen*)ctx;
  copyStr(self->_name, sizeof(self->_name), text);
  return true;
}

bool JoinChannelScreen::keyDone(void* ctx, const char* text) {
  JoinChannelScreen* self = (JoinChannelScreen*)ctx;
  if (!isChannelKeyHex(text)) {
    self->_nav->toast("The key is 32 hex digits");
    return false;
  }
  copyStr(self->_key, sizeof(self->_key), text);
  return true;
}

}  // namespace touch
}  // namespace mishmesh

#endif
