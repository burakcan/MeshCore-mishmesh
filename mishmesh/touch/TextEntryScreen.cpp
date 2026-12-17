#ifdef MISHMESH_TOUCH_UI

#include "TextEntryScreen.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

lv_obj_t* TextEntryScreen::build(AppletStorage* storage, Nav* nav, const char* title, const char* initial,
                                 int maxBytes, Nav::TextFn done, void* ctx, bool number) {
  _nav = nav;
  _done = done;
  _ctx = ctx;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, title, backClicked, this);
  headerButton(h, theme::Icon::Check, doneClicked, this);

  _ta = lv_textarea_create(scr);
  lv_obj_set_width(_ta, LV_PCT(100));
  lv_obj_set_flex_grow(_ta, 1);
  lv_obj_set_style_margin_hor(_ta, theme::space(2), 0);
  lv_obj_set_style_margin_bottom(_ta, theme::space(1), 0);
  limitTextBytes(_ta, maxBytes);
  lv_textarea_set_text(_ta, initial ? initial : "");

  lv_obj_t* kb = _keyboard.create(scr, _ta, storage, nav, false);
  if (number) _keyboard.showNumbers();
  lv_obj_set_width(kb, LV_PCT(100));
  return scr;
}

// The caller stores the text before the screen under this one is rebuilt,
// so it shows the new value.
void TextEntryScreen::finish() {
  if (_done && !_done(_ctx, lv_textarea_get_text(_ta))) return;
  _nav->back();
}

void TextEntryScreen::doneClicked(lv_event_t* e) { ((TextEntryScreen*)lv_event_get_user_data(e))->finish(); }
void TextEntryScreen::backClicked(lv_event_t* e) { ((TextEntryScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
