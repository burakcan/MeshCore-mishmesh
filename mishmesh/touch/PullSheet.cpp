#ifdef MISHMESH_TOUCH_UI

#include "PullSheet.h"
#include "Theme.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

static const uint32_t SNAP_MS = 200;

pull::PressOwner PullSheet::_owner;
PullSheet* PullSheet::_out = nullptr;

void PullSheet::begin(pull::Edge edge, lv_obj_t* panel, int32_t inset, Host* host, OffsetFn onOffset, void* ctx) {
  _edge = edge;
  _panel = panel;
  _inset = inset;
  _host = host;
  _onOffset = onOffset;
  _ctx = ctx;
  lv_obj_t* top = lv_layer_top();

  // Press-locked like everything that pulls: a press never moves on to
  // another object, where another sheet could take the rest of it.
  _scrim = box(lv_obj_get_parent(panel));
  lv_obj_add_flag(_scrim, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_HIDDEN));
  lv_obj_remove_flag(_scrim, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_set_size(_scrim, LV_PCT(100), LV_PCT(100));
  lv_obj_add_style(_scrim, theme::style(theme::Style::Scrim), 0);
  lv_obj_move_to_index(_scrim, lv_obj_get_index(_panel));

  lv_obj_add_flag(_panel, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK | LV_OBJ_FLAG_HIDDEN));
  if (edge == pull::Edge::Bottom) lv_obj_align(_panel, LV_ALIGN_BOTTOM_MID, 0, 0);
  capHeight();
  lv_obj_update_layout(_panel);
  _height = lv_obj_get_height(_panel);
  _open = false;
  setOffset(0);

  lv_obj_add_event_cb(_scrim, dragEvent, LV_EVENT_ALL, this);
  lv_obj_add_event_cb(_panel, dragEvent, LV_EVENT_ALL, this);
  lv_obj_add_event_cb(_scrim, scrimClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_scrim, cancel, LV_EVENT_CANCEL, this);
  if (inset > 0) lv_obj_add_event_cb(top, layerResized, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(_panel, panelResized, LV_EVENT_SIZE_CHANGED, this);
}

// The press stays with obj while the finger moves over the scrim and panel
// it brings out; an object is not press-locked by default.
void PullSheet::pullFrom(lv_obj_t* obj) {
  lv_obj_add_flag(obj, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK));
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  feed(obj);
}

void PullSheet::feed(lv_obj_t* obj) { lv_obj_add_event_cb(obj, dragEvent, LV_EVENT_ALL, this); }

void PullSheet::capHeight() {
  if (_inset > 0) lv_obj_set_style_max_height(_panel, lv_obj_get_height(lv_layer_top()) - _inset, 0);
}

void PullSheet::relayout() {
  lv_obj_update_layout(_panel);
  resized(lv_obj_get_height(_panel));
}

// The new cap re-lays the panel, and its height arrives in panelResized().
void PullSheet::layerResized(lv_event_t* e) {
  PullSheet* s = (PullSheet*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == lv_layer_top()) s->capHeight();
}

void PullSheet::panelResized(lv_event_t* e) {
  PullSheet* s = (PullSheet*)lv_event_get_user_data(e);
  if (s->_panel != lv_event_get_target(e)) return;
  s->resized(lv_obj_get_height(s->_panel));
}

// Open stays open and shut stays shut at the new height.
void PullSheet::resized(int32_t h) {
  if (h == _height) return;
  lv_anim_delete(this, animOffset);
  _dragging = false;
  _height = h;
  setOffset(_open ? h : 0);
  // A close cut short here never reaches animDone().
  if (!_open) settle();
}

void PullSheet::setOffset(int32_t offset) {
  if (offset < 0) offset = 0;
  if (offset > _height) offset = _height;
  _offset = offset;
  lv_obj_set_y(_panel, _edge == pull::Edge::Top ? offset - _height : _height - offset);
  lv_obj_set_style_bg_opa(_scrim, pull::scrimOpa(offset, _height, SCRIM_OPA), 0);
  bool shown = offset > 0;
  if (shown != _shown) {
    _shown = shown;
    if (shown) {
      lv_obj_remove_flag(_scrim, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(_panel, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(_scrim, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(_panel, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (_onOffset != nullptr) _onOffset(_ctx, offset, _height);
}

void PullSheet::animOffset(void* sheet, int32_t offset) { ((PullSheet*)sheet)->setOffset(offset); }

void PullSheet::animDone(lv_anim_t* a) {
  PullSheet* s = (PullSheet*)lv_anim_get_user_data(a);
  if (!s->_open) s->settle();
}

void PullSheet::settle() {
  if (_out == this) _out = nullptr;
  if (!_announced) return;
  _announced = false;
  _host->sheetClosed(this);
}

void PullSheet::snap(bool open) {
  if (_panel == nullptr) return;
  if (open && _out != nullptr && _out != this) return;
  _open = open;
  if (open) announce();
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, this);
  lv_anim_set_exec_cb(&a, animOffset);
  lv_anim_set_values(&a, _offset, open ? _height : 0);
  lv_anim_set_duration(&a, SNAP_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_completed_cb(&a, animDone);
  lv_anim_set_user_data(&a, this);
  lv_anim_start(&a);
}

void PullSheet::announce() {
  _out = this;
  if (_announced) return;
  _announced = true;
  _host->sheetOpened(this, _scrim);
}

bool PullSheet::openNow() {
  if (_panel == nullptr) return false;
  if (_out != nullptr && _out != this) return false;
  lv_anim_delete(this, animOffset);
  _dragging = false;
  _open = true;
  announce();
  setOffset(_height);
  return true;
}

void PullSheet::closeNow() {
  if (_panel == nullptr) return;
  lv_anim_delete(this, animOffset);
  _dragging = false;
  _open = false;
  setOffset(0);
  settle();
}

// Every object the sheet pulls from feeds one drag: a press that moves far
// enough toward opening (or, once open, toward shutting) becomes a pull, and
// the release decides open or shut. A press alone leaves a running snap alone.
// The sheet that pulls first keeps the press to its end, even past shutting,
// and while one sheet is out no other starts.
void PullSheet::dragEvent(lv_event_t* e) {
  PullSheet* s = (PullSheet*)lv_event_get_user_data(e);
  lv_event_code_t code = lv_event_get_code(e);
  // Home can be replaced mid-pull; settle where the finger left the panel.
  if (code == LV_EVENT_DELETE) {
    if (s->_dragging) {
      s->_dragging = false;
      s->snap(pull::settlesOpen(s->_edge, s->_offset, s->_height, 0));
    }
    return;
  }
  if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_RELEASED &&
      code != LV_EVENT_PRESS_LOST)
    return;
  lv_indev_t* indev = lv_indev_active();
  if (indev == nullptr || lv_indev_get_type(indev) != LV_INDEV_TYPE_POINTER) return;
  lv_point_t p;
  lv_indev_get_point(indev, &p);
  if (code == LV_EVENT_PRESSED) {
    _owner.clear();
    s->_pressY = p.y;
    s->_dragging = false;
    s->_dragged = false;
    return;
  }
  int32_t dy = p.y - s->_pressY;
  if (code == LV_EVENT_PRESSING) {
    if (!s->_dragging) {
      if (!pull::startsPull(s->_edge, s->_open, dy)) return;
      if (_out != nullptr && _out != s) return;
      if (!_owner.claim(s)) return;
      _out = s;
      // The press is a pull now, not a tap: nothing under it stays pressed.
      lv_obj_t* pressed = lv_indev_get_active_obj();
      if (pressed != nullptr) lv_obj_remove_state(pressed, LV_STATE_PRESSED);
      // The pull takes over from wherever a snap had got to.
      lv_anim_delete(s, animOffset);
      s->_dragging = s->_dragged = true;
      s->_pressY = p.y;
      s->_pressOffset = s->_offset;
      dy = 0;
    }
    s->setOffset(pull::follow(s->_edge, s->_pressOffset, dy, s->_height));
    return;
  }
  _owner.release(s);
  if (!s->_dragging) return;
  s->_dragging = false;
  lv_point_t v;
  lv_indev_get_vect(indev, &v);
  s->snap(pull::settlesOpen(s->_edge, s->_offset, s->_height, v.y));
}

// A tap off the panel closes it; a drag that started there does not count.
void PullSheet::scrimClicked(lv_event_t* e) {
  PullSheet* s = (PullSheet*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == s->_scrim && !s->_dragged) s->snap(false);
}

void PullSheet::cancel(lv_event_t* e) { ((PullSheet*)lv_event_get_user_data(e))->snap(false); }

}  // namespace touch
}  // namespace mishmesh

#endif
