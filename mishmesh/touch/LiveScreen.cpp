#ifdef MISHMESH_TOUCH_UI

#include "LiveScreen.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

lv_obj_t* LiveScreen::open(Nav* nav, const char* title) {
  unwatch();
  _nav = nav;
  _spinner = nullptr;
  _screen = newScreen();
  lv_obj_set_flex_flow(_screen, LV_FLEX_FLOW_COLUMN);
  _header = header(_screen, title, backClicked, this);
  lv_obj_add_event_cb(_screen, deleted, LV_EVENT_DELETE, this);
  return _screen;
}

void LiveScreen::watch(uint32_t periodMs) {
  unwatch();
  _timer = lv_timer_create(timerFired, periodMs, this);
}

void LiveScreen::unwatch() {
  if (_timer != nullptr) lv_timer_delete(_timer);
  _timer = nullptr;
}

void LiveScreen::onTap(lv_obj_t* obj, int id) {
  lv_obj_set_user_data(obj, (void*)(intptr_t)id);
  lv_obj_add_event_cb(obj, clicked, LV_EVENT_CLICKED, this);
}

lv_obj_t* LiveScreen::row(lv_obj_t* list, const char* text, int id, bool drill, int lead) {
  lv_obj_t* r = settingsRow(list, text, clicked, this, drill, lead);
  lv_obj_set_user_data(r, (void*)(intptr_t)id);
  return r;
}

// Taps on the row reach the switch as VALUE_CHANGED, so only that is listened to.
lv_obj_t* LiveScreen::toggle(lv_obj_t* list, const char* text, int id, bool on) {
  lv_obj_t* sw = switchRow(list, text, on, clicked, this);
  lv_obj_set_user_data(sw, (void*)(intptr_t)id);
  return sw;
}

lv_obj_t* LiveScreen::action(theme::Icon icon, int id) {
  lv_obj_t* b = headerAction(_header, icon, clicked, this);
  lv_obj_set_user_data(b, (void*)(intptr_t)id);
  return b;
}

void LiveScreen::loading(bool on) {
  if (on == (_spinner != nullptr)) return;
  if (!on) {
    lv_obj_delete(_spinner);
    _spinner = nullptr;
    return;
  }
  // On a card of its own: a refresh keeps the old content in view under it.
  _spinner = card(_screen);
  lv_obj_set_size(_spinner, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(_spinner, theme::space(3), 0);
  spinner(_spinner);
  lv_obj_add_flag(_spinner, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_align(_spinner, LV_ALIGN_CENTER, 0, theme::HEADER_H / 2);
}

bool LiveScreen::touching() {
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i != nullptr; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
  return false;
}

void LiveScreen::timerFired(lv_timer_t* t) { ((LiveScreen*)lv_timer_get_user_data(t))->tick(); }

void LiveScreen::clicked(lv_event_t* e) {
  LiveScreen* self = (LiveScreen*)lv_event_get_user_data(e);
  self->tapped((int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)));
}

void LiveScreen::deleted(lv_event_t* e) {
  LiveScreen* self = (LiveScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  self->unwatch();
  self->_screen = nullptr;
  self->closed();
}

void LiveScreen::backClicked(lv_event_t* e) { ((LiveScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
