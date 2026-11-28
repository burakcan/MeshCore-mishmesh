#include "Board2048.h"

namespace mishmesh {

uint32_t Board2048::next() {
  uint32_t x = _rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  _rng = x;
  return x;
}

int Board2048::spawn() {
  int empty = 0;
  for (int i = 0; i < CELLS; i++)
    if (_cells[i] == 0) empty++;
  if (empty == 0) return -1;
  int pick = (int)(next() % (uint32_t)empty);
  for (int i = 0; i < CELLS; i++) {
    if (_cells[i] != 0) continue;
    if (pick-- == 0) {
      _cells[i] = next() % 10 == 0 ? 2 : 1;
      return i;
    }
  }
  return -1;
}

void Board2048::reset() {
  for (int i = 0; i < CELLS; i++) _cells[i] = 0;
  _score = 0;
  _won = _keepGoing = false;
  spawn();
  spawn();
}

// Cell k of line `line`, counted from the edge the tiles move toward.
static int lineCell(Board2048::Dir d, int line, int k) {
  const int n = Board2048::N;
  switch (d) {
    case Board2048::Dir::Left: return line * n + k;
    case Board2048::Dir::Right: return line * n + (n - 1 - k);
    case Board2048::Dir::Up: return k * n + line;
    default: return (n - 1 - k) * n + line;
  }
}

bool Board2048::move(Dir d, Move* out) {
  Move local;
  Move& m = out != nullptr ? *out : local;
  m = Move();
  uint8_t next[CELLS] = {};
  bool changed = false;
  for (int line = 0; line < N; line++) {
    int p = 0;
    bool mergedAt[N] = {};
    for (int k = 0; k < N; k++) {
      int from = lineCell(d, line, k);
      uint8_t e = _cells[from];
      if (e == 0) continue;
      if (p > 0 && !mergedAt[p - 1] && next[lineCell(d, line, p - 1)] == e) {
        int to = lineCell(d, line, p - 1);
        next[to] = e + 1;
        mergedAt[p - 1] = true;
        m.gained += 1u << (e + 1);
        m.slides[m.count++] = {(uint8_t)from, (uint8_t)to, true};
        changed = true;
      } else {
        int to = lineCell(d, line, p++);
        next[to] = e;
        m.slides[m.count++] = {(uint8_t)from, (uint8_t)to, false};
        if (to != from) changed = true;
      }
    }
  }
  if (!changed) {
    m = Move();
    return false;
  }
  for (int i = 0; i < CELLS; i++) {
    _cells[i] = next[i];
    if (next[i] >= WIN_EXP) _won = true;
  }
  _score += m.gained;
  if (_score > _best) _best = _score;
  m.spawned = (int8_t)spawn();
  return true;
}

bool Board2048::canMove() const {
  for (int r = 0; r < N; r++) {
    for (int c = 0; c < N; c++) {
      uint8_t e = _cells[r * N + c];
      if (e == 0) return true;
      if (c + 1 < N && _cells[r * N + c + 1] == e) return true;
      if (r + 1 < N && _cells[(r + 1) * N + c] == e) return true;
    }
  }
  return false;
}

static void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t get32(const uint8_t* p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void Board2048::save(uint8_t* out) const {
  for (int i = 0; i < CELLS / 2; i++) out[i] = (uint8_t)((_cells[2 * i] & 15) | (_cells[2 * i + 1] & 15) << 4);
  put32(out + CELLS / 2, _score);
  put32(out + CELLS / 2 + 4, _best);
  out[CELLS / 2 + 8] = (uint8_t)((_won ? 1 : 0) | (_keepGoing ? 2 : 0));
}

bool Board2048::load(const uint8_t* in, int len) {
  if (in == nullptr || len < SAVE_BYTES) return false;
  uint32_t score = get32(in + CELLS / 2), best = get32(in + CELLS / 2 + 4);
  if (score > best) return false;
  for (int i = 0; i < CELLS / 2; i++) {
    _cells[2 * i] = in[i] & 15;
    _cells[2 * i + 1] = in[i] >> 4;
  }
  _score = score;
  _best = best;
  _won = (in[CELLS / 2 + 8] & 1) != 0;
  _keepGoing = (in[CELLS / 2 + 8] & 2) != 0;
  return true;
}

}  // namespace mishmesh
