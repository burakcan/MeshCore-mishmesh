#ifdef MISHMESH_TOUCH_UI

#include "ComposeScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/core/ThreadLogic.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int KEYBOARD_H = 140;

static struct {
  ConvoKey key;
  char text[MAX_TEXT + 1];
} s_draft;

lv_obj_t* ComposeScreen::build(MessagesService* messages, AppServices* app, AppletStorage* storage, Nav* nav,
                               const ConvoKey& key, const char* seed) {
  _svc = messages;
  _nav = nav;
  _key = key;
  // Channel posts lose room to the "<name>: " prefix MeshCore adds.
  _limit = bodyLimit(key, app ? app->nodeName() : nullptr);

  // A draft belongs to one chat; a reply's mention goes in front of it.
  if (!s_draft.key.equals(key)) {
    s_draft.key = key;
    s_draft.text[0] = '\0';
  }
  char start[MAX_TEXT + 1];
  snprintf(start, sizeof(start), "%s%s", seed ? seed : "", s_draft.text);
  start[utf8FitLen(start, _limit)] = '\0';

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "Message", backClicked, this);
  _counter = label(h, Type::Caption, Token::TextDim, "");
  lv_obj_t* sendBtn = button(h, sendClicked, this);
  lv_obj_add_style(sendBtn, theme::style(theme::Style::AccentButton), 0);
  lv_obj_set_size(sendBtn, theme::HEADER_H + theme::space(4), theme::HEADER_H - theme::space(2));
  lv_obj_set_style_margin_right(sendBtn, theme::space(2), 0);
  lv_obj_center(iconLabel(sendBtn, theme::Icon::Send, 18, Token::OnAccent));

  _ta = lv_textarea_create(scr);
  lv_obj_set_width(_ta, lv_pct(100));
  lv_obj_set_flex_grow(_ta, 1);
  lv_obj_set_style_margin_hor(_ta, theme::space(2), 0);
  lv_obj_set_style_margin_bottom(_ta, theme::space(1), 0);
  lv_textarea_set_placeholder_text(_ta, "Message");
  limitTextBytes(_ta, _limit);
  lv_obj_add_event_cb(_ta, edited, LV_EVENT_VALUE_CHANGED, this);
  lv_textarea_set_text(_ta, start);

  lv_obj_t* kb = _keyboard.create(scr, _ta, storage, nav, true);
  lv_obj_set_size(kb, LV_PCT(100), KEYBOARD_H);

  _screen = scr;
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  updateCounter();
  return scr;
}

void ComposeScreen::updateCounter() {
  char buf[16];
  snprintf(buf, sizeof(buf), "%d/%d", (int)strlen(lv_textarea_get_text(_ta)), _limit);
  setText(_counter, buf);
}

void ComposeScreen::edited(lv_event_t* e) { ((ComposeScreen*)lv_event_get_user_data(e))->updateCounter(); }

void ComposeScreen::send() {
  const char* text = lv_textarea_get_text(_ta);
  if (_svc == nullptr || text[0] == '\0') return;
  if (!_svc->sendText(_key, text)) {
    _nav->alert("Not sent", "The message could not be queued. Your text is kept.");
    return;
  }
  lv_textarea_set_text(_ta, "");
  _nav->back();
}

void ComposeScreen::sendClicked(lv_event_t* e) { ((ComposeScreen*)lv_event_get_user_data(e))->send(); }
void ComposeScreen::backClicked(lv_event_t* e) { ((ComposeScreen*)lv_event_get_user_data(e))->_nav->back(); }

// Whatever is left in the box when the screen goes is the draft; a sent
// message left it empty.
void ComposeScreen::deleted(lv_event_t* e) {
  ComposeScreen* self = (ComposeScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  snprintf(s_draft.text, sizeof(s_draft.text), "%s", lv_textarea_get_text(self->_ta));
  self->_screen = nullptr;
}

}  // namespace touch
}  // namespace mishmesh

#endif
