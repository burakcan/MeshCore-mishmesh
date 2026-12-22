#ifdef MISHMESH_TOUCH_UI

#include "Game2048Screen.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Style;
using theme::Token;
using theme::Type;

static const char* const SAVE_KEY = "g2048";
static const uint32_t SLIDE_MS = 90;
static const uint32_t POP_MS = 140;
static const uint32_t GROW_MS = 120;
// Flash is written on leaving and at game end; this caps what a power cut
// mid-game can lose.
static const uint8_t SAVE_EVERY = 25;
static const int POP_PX = 4;

void Game2048Screen::buildScores() {
  _scores = box(_body);
  lv_obj_set_style_pad_gap(_scores, theme::space(2), 0);
  lv_obj_t** values[] = {&_score, &_best};
  const char* names[] = {"Score", "Best"};
  for (int i = 0; i < 2; i++) {
    lv_obj_t* c = card(_scores);
    lv_obj_set_style_pad_hor(c, theme::space(3), 0);
    lv_obj_set_style_pad_ver(c, theme::space(2), 0);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_height(c, LV_SIZE_CONTENT);
    label(c, Type::Caption, Token::TextDim, names[i]);
    *values[i] = label(c, Type::Title, Token::Text, "0");
  }
}

void Game2048Screen::buildOverlay() {
  _overlay = box(_grid);
  lv_obj_add_style(_overlay, theme::style(Style::Scrim), 0);
  lv_obj_set_style_radius(_overlay, theme::radius(theme::Radius::Card), 0);
  // The shared scrim lets too much of the tiles through to read text over.
  lv_obj_set_style_bg_opa(_overlay, LV_OPA_90, 0);
  lv_obj_set_size(_overlay, LV_PCT(100), LV_PCT(100));
  lv_obj_set_flex_flow(_overlay, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_overlay, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_gap(_overlay, theme::space(2), 0);
  _overlayTitle = label(_overlay, Type::Title, Token::Text, "");
  _overlayBody = label(_overlay, Type::Body, Token::TextDim, "");
  _overlayMain = accentButton(_overlay, "", overlayMain, this);
  _overlayAlt = button(_overlay, overlayAlt, this);
  label(_overlayAlt, Type::BodyStrong, Token::Text, "New game");
  lv_obj_t* buttons[] = {_overlayMain, _overlayAlt};
  for (lv_obj_t* b : buttons) {
    lv_obj_set_size(b, LV_PCT(70), theme::HEADER_H + theme::space(1));
    lv_obj_center(lv_obj_get_child(b, 0));
  }
  lv_obj_add_flag(_overlay, LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t* Game2048Screen::build(AppletStorage* storage, Nav* nav) {
  _storage = storage;
  _nav = nav;
  _sliding = false;
  if (!_loaded) load();

  lv_obj_t* scr = newScreen();
  _screen = scr;
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_t* h = header(scr, "2048", backClicked, this);
  headerAction(h, theme::Icon::Reset, restartClicked, this);

  _body = box(scr);
  lv_obj_set_width(_body, LV_PCT(100));
  lv_obj_set_flex_grow(_body, 1);
  lv_obj_set_style_pad_hor(_body, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_bottom(_body, theme::space(3), 0);
  lv_obj_set_style_pad_gap(_body, theme::space(3), 0);
  // Swipes land here from anywhere under the header; the tiles take no input.
  lv_obj_add_flag(_body, LV_OBJ_FLAG_CLICKABLE);
  // LVGL hands a gesture to the first ancestor without GESTURE_BUBBLE.
  lv_obj_remove_flag(_body, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(_body, gesture, LV_EVENT_GESTURE, this);

  buildScores();

  _grid = card(_body);
  lv_obj_set_style_pad_all(_grid, 0, 0);
  for (int i = 0; i < CELLS; i++) {
    _slots[i] = box(_grid);
    lv_obj_add_style(_slots[i], theme::style(Style::Inset), 0);
  }
  for (int i = 0; i < CELLS; i++) {
    _tiles[i] = box(_grid);
    _shown[i] = 0;
    lv_obj_t* l = lv_label_create(_tiles[i]);
    lv_obj_add_style(l, theme::textStyle(Type::Title), 0);
    lv_obj_center(l);
    lv_obj_add_flag(_tiles[i], LV_OBJ_FLAG_HIDDEN);
  }

  buildOverlay();

  lv_obj_add_event_cb(scr, screenTurned, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  layout();
  sync();
  showScores();
  checkEnd();
  return scr;
}

void Game2048Screen::load() {
  _loaded = true;
  _board.seed(lv_tick_get() * 2654435761u + 1);
  uint8_t blob[Board2048::SAVE_BYTES];
  int n = _storage != nullptr ? _storage->load(SAVE_KEY, blob, sizeof(blob)) : 0;
  bool any = false;
  if (_board.load(blob, n))
    for (int i = 0; i < CELLS; i++) any |= _board.at(i) != 0;
  if (!any) _board.reset();
}

void Game2048Screen::save() {
  _unsaved = 0;
  if (_storage == nullptr) return;
  uint8_t blob[Board2048::SAVE_BYTES];
  _board.save(blob);
  _storage->save(SAVE_KEY, blob, sizeof(blob));
}

void Game2048Screen::newGame() {
  if (_sliding) finishSlide();
  // The tap that asked for it lands at a time the player chose.
  _board.seed(lv_tick_get() * 2654435761u + _board.best() + 1);
  _board.reset();
  lv_obj_add_flag(_overlay, LV_OBJ_FLAG_HIDDEN);
  sync();
  for (int i = 0; i < CELLS; i++) {
    if (_board.at(i) == 0) continue;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, _tiles[i]);
    lv_anim_set_user_data(&a, this);
    lv_anim_set_custom_exec_cb(&a, growExec);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_duration(&a, GROW_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
  }
  showScores();
  save();
}

// Sizes come from the display resolution, not from laid-out objects: this
// also runs from the rotation event, before anything is laid out again.
void Game2048Screen::layout() {
  bool tall = portrait();
  lv_display_t* d = lv_display_get_default();
  int w = lv_display_get_horizontal_resolution(d);
  int h = lv_display_get_vertical_resolution(d);
  int room = h - theme::STATUS_BAR_H - theme::HEADER_H - theme::space(1) - theme::space(3);
  int side = tall ? w - 2 * theme::SIDE_PAD : room;
  if (tall && side > room - 56) side = room - 56;
  _gap = theme::space(1);
  _cell = (side - 5 * _gap) / 4;
  side = 4 * _cell + 5 * _gap;

  lv_obj_set_flex_flow(_body, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_body, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
  // Portrait reads top-down (scores, then the board); landscape puts the
  // board first so it sits at the left edge.
  if (tall) lv_obj_move_to_index(_scores, 0);
  else lv_obj_move_to_index(_scores, 1);
  lv_obj_set_flex_flow(_scores, tall ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
  if (tall) {
    lv_obj_set_size(_scores, side, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(_scores, 0);
  } else {
    lv_obj_set_height(_scores, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(_scores, 1);
  }
  for (int i = 0; i < 2; i++) {
    lv_obj_t* c = lv_obj_get_child(_scores, i);
    lv_obj_set_flex_grow(c, tall ? 1 : 0);
    lv_obj_set_width(c, tall ? LV_SIZE_CONTENT : LV_PCT(100));
  }

  lv_obj_set_size(_grid, side, side);
  for (int i = 0; i < CELLS; i++) {
    lv_obj_set_pos(_slots[i], cellX(i), cellY(i));
    lv_obj_set_size(_slots[i], _cell, _cell);
  }
}

int Game2048Screen::cellX(int cell) const { return _gap + (cell % Board2048::N) * (_cell + _gap); }
int Game2048Screen::cellY(int cell) const { return _gap + (cell / Board2048::N) * (_cell + _gap); }

void Game2048Screen::place(int cell, int inflate) {
  lv_obj_t* t = _tiles[cell];
  lv_obj_set_pos(t, cellX(cell) - inflate, cellY(cell) - inflate);
  lv_obj_set_size(t, _cell + 2 * inflate, _cell + 2 * inflate);
}

// Redraws every tile from the board, each in its own cell's object.
void Game2048Screen::sync() {
  for (int i = 0; i < CELLS; i++) {
    lv_obj_t* t = _tiles[i];
    lv_anim_delete(t, nullptr);
    uint8_t e = _board.at(i);
    if (e == 0) {
      lv_obj_add_flag(t, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    if (_shown[i] != e) {
      if (_shown[i] != 0) lv_obj_remove_style(t, theme::tileStyle(_shown[i]), 0);
      lv_obj_add_style(t, theme::tileStyle(e), 0);
      _shown[i] = e;
    }
    char num[12];
    snprintf(num, sizeof(num), "%lu", (unsigned long)(1ul << e));
    int digits = (int)strlen(num);
    lv_obj_t* l = lv_obj_get_child(t, 0);
    setType(l, digits <= 3 ? Type::Title : digits == 4 ? Type::BodyStrong : Type::Small);
    setText(l, num);
    place(i, 0);
    lv_obj_remove_flag(t, LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_move_foreground(_overlay);
}

void Game2048Screen::showScores() {
  char buf[12];
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)_board.score());
  setText(_score, buf);
  snprintf(buf, sizeof(buf), "%lu", (unsigned long)_board.best());
  setText(_best, buf);
}

void Game2048Screen::swipe(Board2048::Dir d) {
  if (!lv_obj_has_flag(_overlay, LV_OBJ_FLAG_HIDDEN)) return;
  if (_sliding) finishSlide();
  Board2048::Move m;
  if (!_board.move(d, &m)) return;
  _pending = m;
  bool first = true;
  for (int i = 0; i < m.count; i++) {
    const Board2048::Slide& s = m.slides[i];
    if (s.from == s.to) continue;
    bool horizontal = d == Board2048::Dir::Left || d == Board2048::Dir::Right;
    lv_obj_t* t = _tiles[s.from];
    lv_obj_move_foreground(t);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, t);
    lv_anim_set_exec_cb(&a, horizontal ? (lv_anim_exec_xcb_t)lv_obj_set_x : (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_values(&a, horizontal ? cellX(s.from) : cellY(s.from), horizontal ? cellX(s.to) : cellY(s.to));
    lv_anim_set_duration(&a, SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    if (first) {
      lv_anim_set_user_data(&a, this);
      lv_anim_set_completed_cb(&a, slideDone);
      first = false;
    }
    lv_anim_start(&a);
  }
  _sliding = true;
  if (first) finishSlide();
}

void Game2048Screen::slideDone(lv_anim_t* a) {
  Game2048Screen* self = (Game2048Screen*)lv_anim_get_user_data(a);
  if (self->_sliding) self->finishSlide();
}

void Game2048Screen::finishSlide() {
  _sliding = false;
  sync();
  for (int i = 0; i < _pending.count; i++) {
    const Board2048::Slide& s = _pending.slides[i];
    if (!s.merged) continue;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, _tiles[s.to]);
    lv_anim_set_user_data(&a, this);
    lv_anim_set_custom_exec_cb(&a, popExec);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_duration(&a, POP_MS);
    lv_anim_start(&a);
  }
  if (_pending.spawned >= 0) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, _tiles[_pending.spawned]);
    lv_anim_set_user_data(&a, this);
    lv_anim_set_custom_exec_cb(&a, growExec);
    lv_anim_set_values(&a, 0, 100);
    lv_anim_set_duration(&a, GROW_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
  }
  _pending = Board2048::Move();
  showScores();
  if (++_unsaved >= SAVE_EVERY) save();
  checkEnd();
}

static int tileIndex(lv_obj_t* const* tiles, lv_obj_t* t) {
  for (int i = 0; i < Board2048::CELLS; i++)
    if (tiles[i] == t) return i;
  return -1;
}

void Game2048Screen::popExec(lv_anim_t* a, int32_t v) {
  Game2048Screen* self = (Game2048Screen*)lv_anim_get_user_data(a);
  int i = tileIndex(self->_tiles, (lv_obj_t*)a->var);
  if (i < 0) return;
  self->place(i, (lv_trigo_sin((int16_t)(v * 180 / 100)) * POP_PX) >> LV_TRIGO_SHIFT);
}

void Game2048Screen::growExec(lv_anim_t* a, int32_t v) {
  Game2048Screen* self = (Game2048Screen*)lv_anim_get_user_data(a);
  int i = tileIndex(self->_tiles, (lv_obj_t*)a->var);
  if (i < 0) return;
  // Negative inflate shrinks the tile around its cell's center.
  self->place(i, -(self->_cell * (100 - v) * 3 / 10) / 100);
}

void Game2048Screen::checkEnd() {
  if (_board.won()) showOverlay(true);
  else if (!_board.canMove()) showOverlay(false);
}

void Game2048Screen::showOverlay(bool won) {
  char buf[32];
  snprintf(buf, sizeof(buf), "Score %lu", (unsigned long)_board.score());
  setText(_overlayTitle, won ? "2048!" : "No moves left");
  setText(_overlayBody, buf);
  setText(lv_obj_get_child(_overlayMain, 0), won ? "Keep going" : "Try again");
  if (won) lv_obj_remove_flag(_overlayAlt, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_overlayAlt, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(_overlay);
  lv_obj_remove_flag(_overlay, LV_OBJ_FLAG_HIDDEN);
  save();
}

void Game2048Screen::gesture(lv_event_t* e) {
  Game2048Screen* self = (Game2048Screen*)lv_event_get_user_data(e);
  lv_indev_t* in = lv_indev_active();
  if (in == nullptr) return;
  switch (lv_indev_get_gesture_dir(in)) {
    case LV_DIR_LEFT: self->swipe(Board2048::Dir::Left); break;
    case LV_DIR_RIGHT: self->swipe(Board2048::Dir::Right); break;
    case LV_DIR_TOP: self->swipe(Board2048::Dir::Up); break;
    case LV_DIR_BOTTOM: self->swipe(Board2048::Dir::Down); break;
    default: break;
  }
}

void Game2048Screen::restartClicked(lv_event_t* e) {
  Game2048Screen* self = (Game2048Screen*)lv_event_get_user_data(e);
  bool over = !lv_obj_has_flag(self->_overlay, LV_OBJ_FLAG_HIDDEN);
  if (over || self->_board.score() == 0) self->newGame();
  else self->_nav->confirm("New game?", "The current game is lost.", "New game", restartConfirmed, self);
}

void Game2048Screen::restartConfirmed(void* ctx) { ((Game2048Screen*)ctx)->newGame(); }

void Game2048Screen::overlayMain(lv_event_t* e) {
  Game2048Screen* self = (Game2048Screen*)lv_event_get_user_data(e);
  if (self->_board.won()) {
    self->_board.keepGoing();
    lv_obj_add_flag(self->_overlay, LV_OBJ_FLAG_HIDDEN);
    self->save();
    return;
  }
  self->newGame();
}

void Game2048Screen::overlayAlt(lv_event_t* e) { ((Game2048Screen*)lv_event_get_user_data(e))->newGame(); }

void Game2048Screen::screenTurned(lv_event_t* e) {
  Game2048Screen* self = (Game2048Screen*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) != self->_screen || !turned(e)) return;
  self->layout();
  if (self->_sliding) self->finishSlide();
  else self->sync();
}

void Game2048Screen::deleted(lv_event_t* e) {
  Game2048Screen* self = (Game2048Screen*)lv_event_get_user_data(e);
  self->_sliding = false;
  self->_pending = Board2048::Move();
  self->save();
  self->_screen = nullptr;
}

#ifdef MISHMESH_FRAME_PROFILE
void Game2048Screen::devFill(int mode) {
  if (_screen == nullptr) return;
  if (_sliding) finishSlide();
  _board.reset();
  for (int i = 0; i < CELLS; i++) _board.set(i, 0);
  if (mode == 0) {
    for (int i = 0; i < CELLS; i++) _board.set(i, (uint8_t)(i + 1));
  } else if (mode == 1) {
    _board.set(0, 10);
    _board.set(1, 10);
  } else {
    static const uint8_t STUCK[] = {1, 2, 1, 2, 2, 1, 2, 1, 1, 2, 1, 2, 2, 1, 3, 1};
    for (int i = 0; i < CELLS; i++) _board.set(i, STUCK[i]);
  }
  lv_obj_add_flag(_overlay, LV_OBJ_FLAG_HIDDEN);
  sync();
  showScores();
  checkEnd();
}
#endif

void Game2048Screen::backClicked(lv_event_t* e) { ((Game2048Screen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
