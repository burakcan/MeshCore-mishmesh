#ifdef MISHMESH_TOUCH_UI

#include "LockScreen.h"
#include "State.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <mishmesh/sound/Sounds.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int TRACK_H = 48;
static const int KNOB_W = 56;
// A full-width track looks stretched on a narrow portrait screen.
static const int PORTRAIT_TRACK_W = 176;
static const int SHINE_W = 48;
static const uint32_t SHINE_MS = 1800;
static const uint32_t SHINE_PAUSE_MS = 700;
static const uint32_t SPRING_MS = 220;
static const uint32_t FADE_MS = 200;

static void unreadShown(lv_observer_t* o, lv_subject_t* s) {
  fadeShow(lv_observer_get_target_obj(o), lv_subject_get_int(s) > 0);
}

void LockScreen::show(Host* host, sound::SoundEngine* snd) {
  if (_root != nullptr) return;
  _host = host;
  _snd = snd;

  _root = box(lv_layer_top());
  lv_obj_set_size(_root, LV_PCT(100), LV_PCT(100));
  lv_obj_add_style(_root, theme::style(theme::Style::Screen), 0);
  wallpaperBackdrop(_root, _root, false);
  bool glass = wallpaper().has();
  // Taps anywhere but the knob stop here instead of reaching the screen below.
  lv_obj_add_flag(_root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(_root, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_set_style_pad_hor(_root, theme::SIDE_PAD, 0);
  // The bar sits where the shell's does, so unlocking does not move it.
  lv_obj_set_style_pad_top(_root, 0, 0);
  lv_obj_set_style_pad_bottom(_root, theme::space(4), 0);
  lv_obj_set_style_pad_row(_root, theme::space(2), 0);
  lv_obj_set_flex_flow(_root, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_root, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_add_event_cb(_root, backEvent, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_root, rootDeleted, LV_EVENT_DELETE, this);
  // Under any alert or banner already up.
  lv_obj_move_to_index(_root, 0);

  lv_obj_t* bar = box(_root);
  wallZone(bar);
  lv_obj_set_size(bar, LV_PCT(100), theme::STATUS_BAR_H);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(box(bar), 1);
  iconLabel(bar, theme::Icon::Lock, 14, wallInk(Token::TextDim));
  lv_obj_t* right = box(bar);
  lv_obj_set_size(right, LV_SIZE_CONTENT, LV_PCT(100));
  lv_obj_set_flex_grow(right, 1);
  lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_label_bind_text(label(right, Type::Caption, wallInk(Token::TextDim), ""), state::battery(), nullptr);

  lv_obj_t* clock = label(_root, Type::Display, wallInk(Token::Text), "");
  lv_obj_set_height(clock, lv_font_get_line_height(theme::font(Type::Display)) - theme::font(Type::Display)->base_line);
  lv_obj_set_style_margin_top(clock, theme::space(3) + theme::space(2), 0);
  lv_label_bind_text(clock, state::clock(), nullptr);
  lv_label_bind_text(label(_root, Type::Small, wallInk(Token::TextDim), ""), state::date(), nullptr);

  lv_obj_t* unread = card(_root);
  if (glass) setGlass(unread);
  lv_obj_set_size(unread, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_margin_top(unread, theme::space(3), 0);
  lv_obj_set_style_pad_hor(unread, theme::space(4), 0);
  lv_obj_set_style_pad_ver(unread, theme::space(3), 0);
  lv_obj_set_style_pad_row(unread, theme::space(0), 0);
  lv_obj_set_flex_flow(unread, LV_FLEX_FLOW_COLUMN);
  lv_label_bind_text(label(unread, Type::BodyStrong, wallInk(Token::Text), ""), state::unreadTitle(), nullptr);
  lv_obj_t* preview = label(unread, Type::Small, wallInk(Token::TextDim), "");
  oneLine(preview);
  lv_label_bind_text(preview, state::unreadPreview(), nullptr);
  lv_subject_add_observer_obj(state::unreadCount(), unreadShown, unread, nullptr);

  lv_obj_t* spacer = box(_root);
  lv_obj_set_flex_grow(spacer, 1);
  lv_obj_set_width(spacer, LV_PCT(100));

  _track = card(_root);
  if (glass) setGlass(_track);
  lv_obj_remove_flag(_track, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(_track, LV_PCT(100), TRACK_H);
  lv_obj_set_style_pad_all(_track, theme::space(1), 0);
  fitTrack();

  _hint = box(_track);
  lv_obj_set_height(_hint, LV_PCT(100));
  lv_obj_set_x(_hint, KNOB_W);
  _dim = label(_hint, Type::Body, wallInk(Token::TextDim), "slide to unlock");
  lv_obj_set_style_text_align(_dim, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(_dim, LV_ALIGN_LEFT_MID, 0, 0);
  // The shine is the same text, brighter, seen through a window that sweeps
  // across: the window clips it, and the text moves against the window so it
  // stays lined up with the dim copy.
  _shine = box(_hint);
  lv_obj_set_size(_shine, SHINE_W, LV_PCT(100));
  _shineText = label(_shine, Type::Body, wallInk(Token::Text), "slide to unlock");
  lv_obj_set_style_text_align(_shineText, LV_TEXT_ALIGN_CENTER, 0);

  _knob = pressable(_track);
  lv_obj_add_style(_knob, theme::style(theme::Style::AccentButton), 0);
  lv_obj_add_flag(_knob, LV_OBJ_FLAG_PRESS_LOCK);
  lv_obj_set_size(_knob, KNOB_W, LV_PCT(100));
  lv_obj_center(iconLabel(_knob, theme::Icon::Forward, 24, Token::OnAccent));
  lv_obj_add_event_cb(_knob, knobEvent, LV_EVENT_ALL, this);
  lv_obj_update_layout(_root);
  layoutTrack();
  fitWallInk(_root);
  lv_obj_add_event_cb(_track, trackResized, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(_root, rootResized, LV_EVENT_SIZE_CHANGED, this);
}

// The root centers its children, so a capped track sits in the middle.
void LockScreen::fitTrack() {
  lv_obj_set_style_max_width(_track, portrait() ? PORTRAIT_TRACK_W : LV_COORD_MAX, 0);
}

void LockScreen::rootResized(lv_event_t* e) {
  LockScreen* self = (LockScreen*)lv_event_get_user_data(e);
  if (self->_root == lv_event_get_target(e) && turned(e)) self->fitTrack();
}

// Everything along the track follows its width, which a rotation changes
// while the lock is up.
void LockScreen::layoutTrack() {
  int32_t inner = lv_obj_get_content_width(_track);
  _travel = inner - KNOB_W;
  lv_obj_set_width(_hint, _travel);
  lv_obj_set_width(_dim, _travel);
  lv_obj_set_width(_shineText, _travel);
  lv_anim_delete(this, nullptr);
  shineAnim(this, -SHINE_W);

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, this);
  lv_anim_set_exec_cb(&a, shineAnim);
  lv_anim_set_values(&a, -SHINE_W, _travel);
  lv_anim_set_duration(&a, SHINE_MS);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_repeat_delay(&a, SHINE_PAUSE_MS);
  lv_anim_start(&a);
  setKnob(0);
}

void LockScreen::trackResized(lv_event_t* e) {
  LockScreen* self = (LockScreen*)lv_event_get_user_data(e);
  if (self->_root != nullptr && self->_track == lv_event_get_target(e)) self->layoutTrack();
}

void LockScreen::setKnob(int32_t x) {
  if (x < 0) x = 0;
  if (x > _travel) x = _travel;
  lv_obj_set_x(_knob, x);
  // The words are gone by half way.
  int32_t opa = _travel > 0 ? 255 - x * 255 * 2 / _travel : 255;
  lv_obj_set_style_opa(_hint, (lv_opa_t)(opa < 0 ? 0 : opa), 0);
}

void LockScreen::springBack() {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, this);
  lv_anim_set_exec_cb(&a, knobAnim);
  lv_anim_set_values(&a, lv_obj_get_x(_knob), 0);
  lv_anim_set_duration(&a, SPRING_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

void LockScreen::unlock() {
  lv_anim_delete(this, nullptr);
  lv_obj_t* r = _root;
  _root = nullptr;
  lv_group_remove_obj(r);
  lv_obj_fade_out(r, FADE_MS, 0);
  lv_obj_delete_delayed(r, FADE_MS);
  if (_snd != nullptr) _snd->play(sound::SoundId::UiConfirm);
  _host->unlocked();
}

void LockScreen::knobEvent(lv_event_t* e) {
  LockScreen* self = (LockScreen*)lv_event_get_user_data(e);
  lv_event_code_t code = lv_event_get_code(e);
  if (self->_root == nullptr) return;   // fading out
  lv_indev_t* indev = lv_indev_active();
  if (indev == nullptr || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) return;
  lv_point_t p;
  lv_indev_get_point(indev, &p);
  if (code == LV_EVENT_PRESSED) {
    lv_anim_delete(self, knobAnim);
    self->_pressX = p.x;
    self->_pressKnobX = lv_obj_get_x(self->_knob);
  } else if (code == LV_EVENT_PRESSING) {
    self->setKnob(self->_pressKnobX + p.x - self->_pressX);
  } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    if (lv_obj_get_x(self->_knob) >= self->_travel * 9 / 10) {
      self->setKnob(self->_travel);
      self->unlock();
    } else {
      self->springBack();
    }
  }
}

void LockScreen::backEvent(lv_event_t* e) { ((LockScreen*)lv_event_get_user_data(e))->_host->lockBack(); }

void LockScreen::rootDeleted(lv_event_t* e) {
  LockScreen* self = (LockScreen*)lv_event_get_user_data(e);
  if (self->_root != lv_event_get_target(e)) return;
  lv_anim_delete(self, nullptr);
  self->_root = nullptr;
}

void LockScreen::knobAnim(void* self, int32_t x) { ((LockScreen*)self)->setKnob(x); }

void LockScreen::shineAnim(void* self, int32_t x) {
  LockScreen* l = (LockScreen*)self;
  lv_obj_set_x(l->_shine, x);
  lv_obj_align(l->_shineText, LV_ALIGN_LEFT_MID, -x, 0);
}

}  // namespace touch
}  // namespace mishmesh

#endif
