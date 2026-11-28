#pragma once

#include <stdint.h>

namespace mishmesh {

// The 4x4 sliding-tile game, without any drawing. Cells hold exponents
// (0 empty, 1 = 2, 11 = 2048). A move also reports where every tile went so
// a frontend can animate it.
class Board2048 {
public:
  static const int N = 4;
  static const int CELLS = N * N;
  static const uint8_t WIN_EXP = 11;
  enum class Dir : uint8_t { Left, Right, Up, Down };

  struct Slide {
    uint8_t from, to;
    bool merged;  // this tile and another landed on `to` and became one
  };
  struct Move {
    Slide slides[CELLS];
    uint8_t count = 0;
    int8_t spawned = -1;  // cell of the new tile, -1 when none
    uint32_t gained = 0;
  };

  // Packed for AppletStorage: cells two per byte, then score and best.
  static const int SAVE_BYTES = CELLS / 2 + 4 + 4 + 1;

  void seed(uint32_t s) { _rng = s != 0 ? s : 0x9e3779b9u; }
  // Clears the board and places two tiles. Best survives.
  void reset();
  // False (and nothing changes) when no tile can move that way.
  bool move(Dir d, Move* out = nullptr);
  bool canMove() const;
  // Reached a 2048 tile and the player has not chosen to keep going.
  bool won() const { return _won && !_keepGoing; }
  void keepGoing() { _keepGoing = true; }

  uint8_t at(int cell) const { return _cells[cell]; }
  void set(int cell, uint8_t exp) { _cells[cell] = exp; }
  uint32_t score() const { return _score; }
  uint32_t best() const { return _best; }

  void save(uint8_t* out) const;
  // False for a short or corrupt blob; the board is untouched then.
  bool load(const uint8_t* in, int len);

private:
  uint8_t _cells[CELLS] = {};
  uint32_t _score = 0, _best = 0;
  uint32_t _rng = 0x9e3779b9u;
  bool _won = false, _keepGoing = false;

  uint32_t next();
  int spawn();
};

}  // namespace mishmesh
