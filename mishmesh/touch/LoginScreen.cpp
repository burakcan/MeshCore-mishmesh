#ifdef MISHMESH_TOUCH_UI

#include "LoginScreen.h"
#include "ContactRow.h"
#include "Ui.h"
#include <string.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/core/StrUtil.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

lv_obj_t* LoginScreen::build(ContactsService* svc, AppletStorage* storage, Nav* nav, const ContactView& server) {
  _storage = storage;
  memcpy(_pub, server.pubKey, PUBKEY_LEN);
  copyStr(_name, sizeof(_name), server.name);
  _room = server.type == (uint8_t)ContactKind::Room;
  _save = false;
  _form = _wait = nullptr;
  open(nav, _name);
  _ok = headerButton(_header, theme::Icon::Check, nullptr, nullptr);
  lv_obj_remove_state(_ok, LV_STATE_DISABLED);
  onTap(_ok, Submit);
  _login.target(svc, storage, _pub, (ContactKind)server.type);
  if (_login.start(lv_tick_get()) == ServerLogin::State::NeedPassword) showForm("");
  else showWait();
  watch(200);
  return _screen;
}

// What went wrong takes the title's place: the keyboard leaves no room below.
void LoginScreen::showForm(const char* error) {
  if (_wait != nullptr) lv_obj_delete(_wait);
  _wait = nullptr;
  lv_obj_remove_flag(_ok, LV_OBJ_FLAG_HIDDEN);
  setTitle(error[0] == '\0' ? _name : error, error[0] == '\0' ? Token::Text : Token::Danger);

  _form = box(_screen);
  lv_obj_set_width(_form, LV_PCT(100));
  lv_obj_set_flex_grow(_form, 1);
  lv_obj_set_flex_flow(_form, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* line = box(_form);
  lv_obj_set_size(line, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(line, theme::space(2), 0);
  lv_obj_set_style_pad_column(line, theme::space(3), 0);
  lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  _field = lv_textarea_create(line);
  lv_textarea_set_one_line(_field, true);
  lv_textarea_set_placeholder_text(_field, "Password");
  lv_obj_set_flex_grow(_field, 1);
  limitTextBytes(_field, ServerLogin::PASSWORD_MAX);
  lv_textarea_set_text(_field, _login.password());
  _chip = chip(line, "Remember", nullptr, nullptr);
  onTap(_chip, Save);
  setChipChecked(_chip, _save);
  lv_obj_t* gap = box(_form);
  lv_obj_set_size(gap, 1, 1);
  lv_obj_set_flex_grow(gap, 1);
  lv_obj_set_width(_keyboard.create(_form, _field, _storage, _nav, false), LV_PCT(100));
}

void LoginScreen::setTitle(const char* text, Token color) {
  lv_obj_t* title = lv_obj_get_child(_header, 1);
  setText(title, text);
  setColor(title, color);
}

void LoginScreen::showWait() {
  if (_form != nullptr) lv_obj_delete(_form);
  _form = nullptr;
  setTitle(_name, Token::Text);
  lv_obj_add_flag(_ok, LV_OBJ_FLAG_HIDDEN);
  _wait = box(_screen);
  lv_obj_set_width(_wait, LV_PCT(100));
  lv_obj_set_flex_grow(_wait, 1);
  lv_obj_set_flex_flow(_wait, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_wait, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(_wait, theme::space(5), 0);
  spinner(_wait);
  label(_wait, Type::Body, Token::TextDim, "Logging in...");
}

void LoginScreen::submit() {
  if (_form == nullptr) return;
  char password[ServerLogin::PASSWORD_MAX + 1];
  copyStr(password, sizeof(password), lv_textarea_get_text(_field));
  _login.submit(password, lv_tick_get());
  showWait();
}

void LoginScreen::tapped(int id) {
  if (id == Submit) {
    submit();
    return;
  }
  _save = !_save;
  setChipChecked(_chip, _save);
}

void LoginScreen::finish() {
  unwatch();
  if (_save && _login.canRemember()) _login.remember();
  _nav->replace();
  if (_room) _nav->openChat(directKey(_pub), _name);
  else _nav->openRepeater(_pub);
}

void LoginScreen::tick() {
  if (_form != nullptr) return;
  switch (_login.poll(lv_tick_get())) {
    case ServerLogin::State::LoggedIn: finish(); break;
    case ServerLogin::State::Rejected: showForm("Wrong password"); break;
    // Servers ignore a wrong password rather than refuse it.
    case ServerLogin::State::NoReply: showForm("No reply, check password"); break;
    case ServerLogin::State::NeedPassword: showForm(""); break;
    default: break;
  }
}

}  // namespace touch
}  // namespace mishmesh

#endif
