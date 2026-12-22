#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/AppletStorage.h>
#include <mishmesh/games/Board2048.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// 2048 on the touch screen: swipe anywhere below the header. The board
// outlives the screen (it lives here, not in the LVGL objects), so leaving
// and coming back resumes; it reaches flash when the screen closes, when a
// game ends and every few moves.
class Game2048Screen {
public:
  lv_obj_t* build(AppletStorage* storage, Nav* nav);
#ifdef MISHMESH_FRAME_PROFILE
  // Test boards: 0 every tile 2..65536, 1 one move from 2048, 2 game over.
  void devFill(int mode);
#endif

private:
  static const int CELLS = Board2048::CELLS;

  Board2048 _board;
  bool _loaded = false;
  uint8_t _unsaved = 0;
  AppletStorage* _storage = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _body = nullptr;
  lv_obj_t* _scores = nullptr;
  lv_obj_t* _grid = nullptr;
  lv_obj_t* _slots[CELLS] = {};
  lv_obj_t* _tiles[CELLS] = {};
  uint8_t _shown[CELLS] = {};  // exponent each tile is styled for
  lv_obj_t* _score = nullptr;
  lv_obj_t* _best = nullptr;
  lv_obj_t* _overlay = nullptr;
  lv_obj_t* _overlayTitle = nullptr;
  lv_obj_t* _overlayBody = nullptr;
  lv_obj_t* _overlayMain = nullptr;
  lv_obj_t* _overlayAlt = nullptr;
  int _cell = 0;
  int _gap = 0;
  bool _sliding = false;
  Board2048::Move _pending;

  void load();
  void save();
  void newGame();
  void buildScores();
  void buildOverlay();
  void layout();
  int cellX(int cell) const;
  int cellY(int cell) const;
  void place(int cell, int inflate);
  void sync();
  void showScores();
  void swipe(Board2048::Dir d);
  void finishSlide();
  void checkEnd();
  void showOverlay(bool won);

  static void slideDone(lv_anim_t* a);
  static void popExec(lv_anim_t* a, int32_t v);
  static void growExec(lv_anim_t* a, int32_t v);
  static void gesture(lv_event_t* e);
  static void restartClicked(lv_event_t* e);
  static void restartConfirmed(void* ctx);
  static void overlayMain(lv_event_t* e);
  static void overlayAlt(lv_event_t* e);
  static void screenTurned(lv_event_t* e);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
