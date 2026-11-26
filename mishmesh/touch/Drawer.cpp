#ifdef MISHMESH_TOUCH_UI

#include "Drawer.h"
#include <mishmesh/core/Wifi.h>
#include "State.h"
#include "Ui.h"
#include <string.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/Sounds.h>
#include <stdio.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Style;
using theme::Token;
using theme::Type;

static const int PILL_H = 44;
static const int DOT = 32;
static const int DOT_TALL = 26;
static const int ROUND = 38;
static const int SLIDER_H = 38;
static const int HANDLE_W = 36;
static const uint32_t SNAP_MS = 200;
static const uint32_t FLASH_MS = 2000;
static const int32_t DRAG_START = 8;   // px before a press becomes a pull
static const int32_t FLICK = 8;        // px per input sample (~500 px/s) that counts as a flick
static const lv_opa_t SCRIM_OPA = LV_OPA_60;

// Children of a pill, and of its text, in the order pill() creates them.
enum { PILL_DOT, PILL_TEXT };
enum { TEXT_NAME, TEXT_STATE };

static Icon tileIcon(QuickTile t) {
  switch (t) {
    case QuickTile::Ble: return Icon::Bluetooth;
    case QuickTile::Gps: return Icon::Satellite;
    case QuickTile::Advert: return Icon::Radio;
    case QuickTile::Wifi: return Icon::Wifi;
    default: return Icon::Moon;
  }
}

// The theme's checked and pressed looks carry their own radius, and a style
// for a state outranks a plain local one, so round goes on each state.
static void roundAlways(lv_obj_t* b) {
  static const lv_state_t STATES[] = {LV_STATE_DEFAULT, LV_STATE_CHECKED, LV_STATE_PRESSED,
                                      (lv_state_t)(LV_STATE_CHECKED | LV_STATE_PRESSED)};
  for (lv_state_t st : STATES) lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, st);
}

static lv_obj_t* row(lv_obj_t* parent) {
  lv_obj_t* r = box(parent);
  lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(r, theme::space(3), 0);
  return r;
}

void Drawer::begin(lv_obj_t* statusBar, AppServices* app, sound::SoundEngine* snd, DisplayDriver* panel,
                   Host* host) {
  _app = app;
  _snd = snd;
  _display = panel;
  _host = host;
  lv_obj_t* top = lv_layer_top();

  // At the top edge, between the status bar's left text and icons: a hint
  // that the bar pulls down.
  _hint = box(statusBar);
  lv_obj_add_flag(_hint, (lv_obj_flag_t)(LV_OBJ_FLAG_IGNORE_LAYOUT | LV_OBJ_FLAG_FLOATING));
  lv_obj_add_style(_hint, theme::style(Style::SwitchTrack), 0);
  lv_obj_set_size(_hint, HANDLE_W, 4);
  lv_obj_align(_hint, LV_ALIGN_TOP_MID, 0, 3 - lv_obj_get_style_pad_top(statusBar, LV_PART_MAIN));

  _scrim = box(top);
  lv_obj_add_flag(_scrim, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
  lv_obj_remove_flag(_scrim, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_set_size(_scrim, LV_PCT(100), LV_PCT(100));
  lv_obj_add_style(_scrim, theme::style(Style::Scrim), 0);

  // The panel runs up behind the status bar, which stays on top of it.
  _panel = box(top);
  lv_obj_add_flag(_panel, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
  lv_obj_add_style(_panel, theme::style(Style::Card), 0);
  lv_obj_set_width(_panel, LV_PCT(100));
  lv_obj_set_height(_panel, LV_SIZE_CONTENT);
  lv_obj_set_style_radius(_panel, 0, 0);
  lv_obj_set_style_border_side(_panel, LV_BORDER_SIDE_BOTTOM, 0);
  lv_obj_set_style_pad_hor(_panel, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_top(_panel, theme::STATUS_BAR_H + theme::space(2), 0);
  lv_obj_set_style_pad_bottom(_panel, theme::space(2), 0);
  lv_obj_set_flex_flow(_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_user_data(_panel, this);

  // Bluetooth and GPS as pills, the sliders with their buttons, then Wi-Fi and
  // Advert.
  QuickTile all[QUICK_TILE_COUNT];
  int n = quickTiles(app, all);
  _count = 0;
  _pills = row(_panel);
  for (int t = 0; t < n; t++)
    if (all[t] == QuickTile::Ble || all[t] == QuickTile::Gps) pill(_pills, all[t]);
  _middle = row(_panel);
  lv_obj_t* lightRow = row(_panel);
  _brightness = pillSlider(lightRow, Icon::Sun, UiPrefs::BACKLIGHT_MIN, 255, brightnessChanged);
  round(lightRow, QuickTile::Theme, Icon::Moon);
  for (int t = 0; t < n; t++)
    if (all[t] == QuickTile::Rotate) round(lightRow, all[t], Icon::Reset);
  lv_obj_t* soundRow = row(_panel);
  // A speaker takes any level; a buzzer has its four steps.
  _fine = snd != nullptr && snd->hasFineVolume();
  _volume = pillSlider(soundRow, Icon::Volume, 0, _fine ? 100 : 3, volumeChanged);
  _mute = pressable(soundRow);
  roundLook(_mute);
  lv_obj_center(iconLabel(_mute, Icon::VolumeOff, 18, Token::Text));
  lv_obj_add_event_cb(_mute, muteClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_mute, dragEvent, LV_EVENT_ALL, this);
  _bottom = row(_panel);
  for (int t = 0; t < n; t++)
    if (all[t] == QuickTile::Wifi) pill(_bottom, all[t]);
  pill(_bottom, QuickTile::Advert);
  _filler = box(_pills);
  // Width only: an object's default height would stretch the row.
  lv_obj_set_height(_filler, 0);
  lv_obj_set_flex_grow(_filler, 1);
  arrange();

  // The handle says the panel can be pushed back up.
  lv_obj_t* handle = box(_panel);
  lv_obj_add_style(handle, theme::style(Style::SwitchTrack), 0);
  lv_obj_set_size(handle, HANDLE_W, 4);

  lv_obj_update_layout(_panel);
  _height = lv_obj_get_height(_panel);
  setY(-_height);
  _target = -_height;
  lv_obj_move_foreground(statusBar);

  pullFrom(statusBar);
  lv_obj_add_event_cb(_scrim, dragEvent, LV_EVENT_ALL, this);
  lv_obj_add_event_cb(_panel, dragEvent, LV_EVENT_ALL, this);
  lv_obj_add_event_cb(_scrim, scrimClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_scrim, cancel, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(top, layerResized, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(_panel, panelResized, LV_EVENT_SIZE_CHANGED, this);
  _timer = lv_timer_create(tick, 1000, this);
  lv_timer_pause(_timer);
}

// The press stays with obj while the finger moves over the scrim and panel
// it brings out; an object is not press-locked by default.
void Drawer::pullFrom(lv_obj_t* obj) {
  lv_obj_add_flag(obj, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK));
  lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  lv_obj_add_event_cb(obj, dragEvent, LV_EVENT_ALL, this);
}

// Landscape: Bluetooth and GPS above the sliders, Wi-Fi and Advert below.
// Portrait packs them two to a row above the sliders, in the order Bluetooth,
// Wi-Fi, GPS, Advert, with tighter insides so "Bluetooth" still fits half a
// row. A pill left alone keeps its half: the filler takes the other. The panel
// is sized after layout, in panelResized().
void Drawer::arrange() {
  static const QuickTile PORTRAIT_ORDER[] = {QuickTile::Ble, QuickTile::Wifi, QuickTile::Gps, QuickTile::Advert};
  static const QuickTile LANDSCAPE_ORDER[] = {QuickTile::Ble, QuickTile::Gps, QuickTile::Wifi, QuickTile::Advert};
  bool tall = portrait();
  lv_obj_t* rows[] = {_pills, _middle, _bottom};
  int inRow[3] = {0, 0, 0};
  int placed = 0;
  for (QuickTile t : tall ? PORTRAIT_ORDER : LANDSCAPE_ORDER) {
    int i = 0;
    while (i < _count && _tiles[i] != t) i++;
    if (i == _count) continue;
    // Pairs in order: portrait stacks them on top, landscape splits them
    // above and below the sliders.
    int r = tall ? placed / 2 : (placed < 2 ? 0 : 2);
    placed++;
    lv_obj_t* b = _tile[i];
    if (lv_obj_get_parent(b) != rows[r]) lv_obj_set_parent(b, rows[r]);
    lv_obj_move_to_index(b, inRow[r]++);
    pillShape(b, t, tall);
  }
  lv_obj_add_flag(_filler, LV_OBJ_FLAG_HIDDEN);
  for (int r = 0; r < 3; r++) {
    if (inRow[r] > 0) lv_obj_remove_flag(rows[r], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(rows[r], LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_pad_column(rows[r], theme::space(tall ? 2 : 3), 0);
    if (inRow[r] == 1) {
      if (lv_obj_get_parent(_filler) != rows[r]) lv_obj_set_parent(_filler, rows[r]);
      lv_obj_move_to_index(_filler, 1);
      lv_obj_remove_flag(_filler, LV_OBJ_FLAG_HIDDEN);
    }
  }
  lv_obj_set_style_pad_hor(_panel, tall ? theme::space(3) : theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_row(_panel, theme::space(tall ? 2 : 3), 0);
}

// Half a portrait row is ~110 px; at the landscape insides "Bluetooth" would
// end in dots there.
void Drawer::pillShape(lv_obj_t* b, QuickTile t, bool tall) {
  lv_obj_set_style_pad_hor(b, tall ? theme::space(1) : theme::space(1) + 2, 0);
  lv_obj_set_style_pad_column(b, theme::space(tall ? 1 : 3), 0);
  int dot = tall ? DOT_TALL : DOT;
  lv_obj_set_size(lv_obj_get_child(b, PILL_DOT), dot, dot);
  if (t == QuickTile::Advert)
    setText(lv_obj_get_child(lv_obj_get_child(b, PILL_TEXT), TEXT_NAME), tall ? quickTileName(t) : "Send advert");
}

// Turned with the drawer up or down: the scrim and panel follow the layer by
// themselves, the pills rearrange, and the panel's new height arrives in
// panelResized().
void Drawer::layerResized(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == lv_layer_top() && turned(e)) d->arrange();
}

// Open stays open and shut stays shut at the new height.
void Drawer::panelResized(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (d->_panel != lv_event_get_target(e)) return;
  int32_t h = lv_obj_get_height(d->_panel);
  if (h == d->_height) return;
  bool open = d->_target == 0;
  lv_anim_delete(d->_panel, animY);
  d->_dragging = false;
  d->_height = h;
  d->_target = open ? 0 : -h;
  d->setY(d->_target);
  // A close cut short here never reaches animDone().
  if (!open) d->release();
}

// A round button; on (checked) fills with the accent.
void Drawer::roundLook(lv_obj_t* b) {
  lv_obj_set_size(b, ROUND, ROUND);
  roundAlways(b);
  lv_obj_add_style(b, theme::style(Style::AccentButton), LV_STATE_CHECKED);
}

void Drawer::round(lv_obj_t* parent, QuickTile t, Icon icon) {
  lv_obj_t* b = pressable(parent);
  roundLook(b);
  lv_obj_center(iconLabel(b, icon, 18, Token::Text));
  track(b, t);
}

// A wide rounded button: a dot holding the icon (filled when on), the name
// and the state under it.
void Drawer::pill(lv_obj_t* parent, QuickTile t) {
  lv_obj_t* b = pressable(parent);
  lv_obj_set_height(b, PILL_H);
  // Side by side in a row they share it; alone in the column, full width.
  if (parent == _panel) lv_obj_set_width(b, LV_PCT(100));
  else lv_obj_set_flex_grow(b, 1);
  roundAlways(b);
  lv_obj_set_style_pad_hor(b, theme::space(1) + 2, 0);
  lv_obj_set_style_pad_column(b, theme::space(3), 0);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_t* dot = box(b);
  lv_obj_add_style(dot, theme::style(Style::SwitchTrack), 0);
  lv_obj_set_size(dot, DOT, DOT);
  lv_obj_center(iconLabel(dot, tileIcon(t), 16, Token::Text));
  lv_obj_t* text = box(b);
  lv_obj_set_size(text, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  oneLine(label(text, Type::BodyStrong, Token::Text, quickTileName(t)));
  oneLine(label(text, Type::Caption, Token::TextDim, ""));
  track(b, t);
}

void Drawer::track(lv_obj_t* b, QuickTile t) {
  int i = _count++;
  _tiles[i] = t;
  _tile[i] = b;
  lv_obj_set_user_data(b, (void*)(intptr_t)i);
  lv_obj_add_event_cb(b, tileShort, LV_EVENT_SHORT_CLICKED, this);
  if (t == QuickTile::Advert || t == QuickTile::Wifi) lv_obj_add_event_cb(b, tileLong, LV_EVENT_LONG_PRESSED, this);
  lv_obj_add_event_cb(b, dragEvent, LV_EVENT_ALL, this);
}

// A thick slider, the fill rounded at its end and the icon inside the track,
// no knob: drag anywhere along it.
lv_obj_t* Drawer::pillSlider(lv_obj_t* parent, Icon icon, int32_t min, int32_t max, lv_event_cb_t onChange) {
  lv_obj_t* s = lv_slider_create(parent);
  lv_obj_set_flex_grow(s, 1);
  lv_obj_set_height(s, SLIDER_H);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_radius(s, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_TRANSP, LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, 0, LV_PART_KNOB);
  lv_slider_set_range(s, min, max);
  lv_obj_t* i = iconLabel(s, icon, 18, Token::Text);
  lv_obj_align(i, LV_ALIGN_LEFT_MID, theme::space(4), 0);
  lv_obj_add_event_cb(s, onChange, LV_EVENT_VALUE_CHANGED, this);
  lv_obj_add_event_cb(s, onChange, LV_EVENT_RELEASED, this);
  return s;
}

// State lines start with a capital; a caption can also show an action's
// result for a moment.
void Drawer::refresh() {
  for (int i = 0; i < _count; i++) {
    lv_obj_t* b = _tile[i];
    QuickTile t = _tiles[i];
    // Theme's button is lit while the dark scheme is on, Rotate's in portrait.
    bool on = t == QuickTile::Theme ? !quickTileOn(t, _app, _snd) : quickTileOn(t, _app, _snd);
    if (t == QuickTile::Theme || t == QuickTile::Rotate) {
      if (on) lv_obj_add_state(b, LV_STATE_CHECKED);
      else lv_obj_remove_state(b, LV_STATE_CHECKED);
      setColor(lv_obj_get_child(b, 0), on ? Token::OnAccent : Token::Text);
      continue;
    }
    lv_obj_t* dot = lv_obj_get_child(b, PILL_DOT);
    lv_obj_set_style_bg_color(dot, theme::color(on ? Token::Accent : Token::Line), 0);
    setColor(lv_obj_get_child(dot, 0), on ? Token::OnAccent : Token::Text);
    if (i == _flashTile && (int32_t)(_flashUntil - lv_tick_get()) > 0) continue;
    char st[36];
    quickTileState(t, _app, _snd, st, sizeof(st), true);
    setText(lv_obj_get_child(lv_obj_get_child(b, PILL_TEXT), TEXT_STATE), st);
  }
  bool muted = level() == 0;
  if (muted) lv_obj_add_state(_mute, LV_STATE_CHECKED);
  else lv_obj_remove_state(_mute, LV_STATE_CHECKED);
  setColor(lv_obj_get_child(_mute, 0), muted ? Token::OnAccent : Token::Text);
  if (!lv_obj_has_state(_volume, LV_STATE_PRESSED)) lv_slider_set_value(_volume, level(), LV_ANIM_ON);
  if (!lv_obj_has_state(_brightness, LV_STATE_PRESSED))
    lv_slider_set_value(_brightness, uiPrefs().backlight(), LV_ANIM_OFF);
}

// The slider's scale: 0..100 on a speaker, the four levels on a buzzer.
int Drawer::level() const {
  if (_snd == nullptr || _snd->volume() == sound::VolumeLevel::Mute) return 0;
  return _fine ? uiPrefs().volume() : (int)_snd->volume();
}

// The sound follows the slider as it moves; the chirp and the save wait for
// the finger to lift.
void Drawer::volumeChanged(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  int v = lv_slider_get_value(d->_volume);
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    d->apply(v, false);
    return;
  }
  d->apply(v, true);
}

// Zero is mute either way. A fine level rides on the engine's top step.
void Drawer::apply(int v, bool save) {
  if (_snd == nullptr) return;
  uint8_t step = _fine ? (v > 0 ? (uint8_t)sound::VolumeLevel::High : 0) : (uint8_t)v;
  if (_fine) _snd->setFineVolume((uint8_t)v);
  _snd->setVolume((sound::VolumeLevel)step);
  if (!save) return;
  if (v > 0) _unmuted = v;
  if (_fine) uiPrefs().setVolume(v);
  if (_app != nullptr) _app->setSoundVolume(step);
  if (v > 0) _snd->play(sound::SoundId::UiConfirm);
  refresh();
}

// Mute remembers the level it took away.
void Drawer::muteClicked(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (d->_dragged || d->_snd == nullptr) return;
  int now = d->level();
  if (now > 0) d->_unmuted = now;
  d->apply(now > 0 ? 0 : (d->_unmuted > 0 ? d->_unmuted : (d->_fine ? 60 : 2)), true);
}

void Drawer::brightnessChanged(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  int v = lv_slider_get_value(d->_brightness);
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    if (d->_display != nullptr) d->_display->setBrightness((uint8_t)v);
    return;
  }
  uiPrefs().setBacklight(v);
}

// The scrim darkens with how far the panel is out.
void Drawer::setY(int32_t y) {
  if (y > 0) y = 0;
  if (y < -_height) y = -_height;
  _y = y;
  lv_obj_set_y(_panel, y);
  lv_opa_t opa = (lv_opa_t)((int32_t)SCRIM_OPA * (_height + y) / (_height > 0 ? _height : 1));
  lv_obj_set_style_bg_opa(_scrim, opa, 0);
  // The panel brings its own handle; the hint fades out as it comes.
  lv_obj_set_style_opa(_hint, (lv_opa_t)(LV_OPA_COVER - opa * LV_OPA_COVER / SCRIM_OPA), 0);
  bool shown = y > -_height;
  if (shown != _shown) {
    _shown = shown;
    if (shown) {
      lv_obj_remove_flag(_scrim, LV_OBJ_FLAG_HIDDEN);
      lv_obj_remove_flag(_panel, LV_OBJ_FLAG_HIDDEN);
      refresh();
      lv_timer_resume(_timer);
    } else {
      lv_obj_add_flag(_scrim, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(_panel, LV_OBJ_FLAG_HIDDEN);
      lv_timer_pause(_timer);
    }
  }
}

void Drawer::animY(void* panel, int32_t y) {
  ((Drawer*)lv_obj_get_user_data((lv_obj_t*)panel))->setY(y);
}

void Drawer::animDone(lv_anim_t* a) {
  Drawer* d = (Drawer*)lv_anim_get_user_data(a);
  if (d->_target != 0) d->release();
}

// The shell is told once when the drawer starts opening and once when it is
// gone, however it closes.
void Drawer::release() {
  if (!_announced) return;
  _announced = false;
  _host->drawerClosed();
}

void Drawer::snap(bool open) {
  int32_t to = open ? 0 : -_height;
  _target = to;
  if (open && !_announced) {
    _announced = true;
    _host->drawerOpened(_scrim);
  }
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _panel);
  lv_anim_set_exec_cb(&a, animY);
  lv_anim_set_values(&a, _y, to);
  lv_anim_set_duration(&a, SNAP_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_completed_cb(&a, animDone);
  lv_anim_set_user_data(&a, this);
  lv_anim_start(&a);
}

void Drawer::closeNow() {
  if (_panel == nullptr) return;
  lv_anim_delete(_panel, animY);
  _dragging = false;
  _target = -_height;
  setY(-_height);
  release();
}

// The status bar, Home, the scrim, the panel and the tiles all feed one drag: a press that
// moves far enough vertically becomes a pull, and the release decides open or
// shut. A press alone leaves a running snap alone.
void Drawer::dragEvent(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  lv_event_code_t code = lv_event_get_code(e);
  // Home can be replaced mid-pull; settle where the finger left the panel.
  if (code == LV_EVENT_DELETE) {
    if (d->_dragging) {
      d->_dragging = false;
      d->snap(d->_y > -d->_height / 2);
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
    d->_pressY = p.y;
    d->_dragging = false;
    d->_dragged = false;
    return;
  }
  int32_t dy = p.y - d->_pressY;
  if (code == LV_EVENT_PRESSING) {
    if (!d->_dragging) {
      bool opening = d->_target != 0;
      if (!(opening && dy > DRAG_START) && !(!opening && dy < -DRAG_START)) return;
      // The pull takes over from wherever a snap had got to.
      lv_anim_delete(d->_panel, animY);
      d->_dragging = d->_dragged = true;
      d->_pressY = p.y;
      d->_pressPanelY = d->_y;
      dy = 0;
    }
    d->setY(d->_pressPanelY + dy);
    return;
  }
  if (!d->_dragging) return;
  d->_dragging = false;
  lv_point_t v;
  lv_indev_get_vect(indev, &v);
  bool open = v.y > FLICK ? true : v.y < -FLICK ? false : d->_y > -d->_height / 2;
  d->snap(open);
}

// A tap below the panel closes it; a drag that started there does not count.
void Drawer::scrimClicked(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == d->_scrim && !d->_dragged) d->snap(false);
}

void Drawer::cancel(lv_event_t* e) { ((Drawer*)lv_event_get_user_data(e))->snap(false); }

void Drawer::activate(int i, bool longPress) {
  // Wi-Fi's settings: on a hold, or when switching on has nothing to join.
  if (_tiles[i] == QuickTile::Wifi && _app->wifi() != nullptr &&
      (longPress || (!_app->wifi()->enabled() && _app->wifi()->savedCount() == 0))) {
    if (!_app->wifi()->enabled()) _app->wifi()->setEnabled(true);
    _host->openWifi();
    return;
  }
  const char* msg = quickTileActivate(_tiles[i], longPress, _app, _snd);
  if (_tiles[i] == QuickTile::Theme) _host->themeChanged();
  refresh();
  // Results the pill cannot show by itself.
  if ((_tiles[i] == QuickTile::Advert || _tiles[i] == QuickTile::Gps) && msg != nullptr) {
    _flashTile = i;
    _flashUntil = lv_tick_get() + FLASH_MS;
    setText(lv_obj_get_child(lv_obj_get_child(_tile[i], PILL_TEXT), TEXT_STATE), msg);
  }
}

void Drawer::tileShort(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (d->_dragged) return;
  d->activate((int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)), false);
}

void Drawer::tileLong(lv_event_t* e) {
  Drawer* d = (Drawer*)lv_event_get_user_data(e);
  if (d->_dragged) return;
  d->activate((int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)), true);
}

void Drawer::tick(lv_timer_t* t) { ((Drawer*)lv_timer_get_user_data(t))->refresh(); }

}  // namespace touch
}  // namespace mishmesh

#endif
