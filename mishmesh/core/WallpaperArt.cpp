#include "WallpaperArt.h"
#include "SdCard.h"

#include <math.h>
#include <string.h>

namespace mishmesh {

namespace {

struct Rgb {
  float r, g, b;
};

Rgb hex(uint32_t c) { return {(float)((c >> 16) & 0xFF), (float)((c >> 8) & 0xFF), (float)(c & 0xFF)}; }

Rgb mix(const Rgb& a, const Rgb& b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
uint8_t clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }

// An 8-bit gradient cut to 565 shows bands a few pixels wide; an ordered
// dither hides them and, unlike noise, stays the same on every rebuild.
const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

uint16_t packAt(const Rgb& c, int x, int y) {
  int d = BAYER[y & 3][x & 3];
  return wallPack(clamp8((int)c.r + (d >> 1)), clamp8((int)c.g + (d >> 2)), clamp8((int)c.b + (d >> 1)));
}

Rgb unpackRgb(uint16_t px) {
  uint8_t r, g, b;
  wallUnpack(px, r, g, b);
  return {(float)r, (float)g, (float)b};
}

void blendAt(uint16_t* px, int w, int x, int y, const Rgb& c, float a) {
  uint16_t& p = px[y * w + x];
  p = packAt(mix(unpackRgb(p), c, a), x, y);
}

struct Blob {
  float fx, fy;   // center, fraction of the screen
  uint32_t color;
  float reach;    // CSS stop: fraction of the distance to the farthest corner
};

float farthestCorner(float cx, float cy, int w, int h) {
  float dx = cx > w - cx ? cx : w - cx;
  float dy = cy > h - cy ? cy : h - cy;
  return sqrtf(dx * dx + dy * dy);
}

void drawAurora(uint16_t* px, int w, int h) {
  // Listed top first, as CSS stacks background layers.
  static const Blob BLOBS[] = {{0.20f, 0.30f, 0x2F7FD8, 0.45f},
                               {0.75f, 0.25f, 0x7D45D6, 0.40f},
                               {0.60f, 0.85f, 0x169C78, 0.45f},
                               {0.10f, 0.90f, 0xC92E86, 0.35f}};
  const int N = sizeof(BLOBS) / sizeof(BLOBS[0]);
  float cx[N], cy[N], inv2[N];
  Rgb col[N];
  for (int i = 0; i < N; i++) {
    cx[i] = BLOBS[i].fx * w;
    cy[i] = BLOBS[i].fy * h;
    float reach = BLOBS[i].reach * farthestCorner(cx[i], cy[i], w, h);
    inv2[i] = 1.0f / (reach * reach);
    col[i] = hex(BLOBS[i].color);
  }
  const Rgb bg = hex(0x101830);
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      Rgb c = bg;
      for (int i = N - 1; i >= 0; i--) {
        float dx = x + 0.5f - cx[i], dy = y + 0.5f - cy[i];
        float q = (dx * dx + dy * dy) * inv2[i];
        if (q >= 1.0f) continue;
        // (1 - d^2/R^2)^2 is within a few percent of the mockup's blurred
        // linear stop and needs no square root per pixel.
        c = mix(c, col[i], (1.0f - q) * (1.0f - q));
      }
      px[y * w + x] = packAt(c, x, y);
    }
  }
}

// x0 y0, then per segment c1x c1y c2x c2y x y: a cubic Bezier chain with x
// rising along it, and the area below it filled.
struct Ridge {
  const float* pts;
  int segs;
  uint32_t color;
};

float bez(float a, float b, float c, float d, float t) {
  float u = 1.0f - t;
  return u * u * u * a + 3.0f * u * u * t * b + 3.0f * u * t * t * c + t * t * t * d;
}

// Ridge height in 320x240 units at column xs.
float ridgeY(const Ridge& r, float xs) {
  const float* p = r.pts;
  for (int s = 0; s < r.segs; s++, p += 6) {
    if (xs > p[6] && s < r.segs - 1) continue;
    float lo = 0.0f, hi = 1.0f;
    for (int i = 0; i < 14; i++) {
      float mid = (lo + hi) * 0.5f;
      if (bez(p[0], p[2], p[4], p[6], mid) < xs) lo = mid;
      else hi = mid;
    }
    return bez(p[1], p[3], p[5], p[7], (lo + hi) * 0.5f);
  }
  return 240.0f;
}

const int MAX_RIDGES = 3;

// Background from bg(y) and up to three ridges, painted bottom layer first.
template <typename Bg>
void drawRidges(uint16_t* px, int w, int h, const Ridge* ridges, int n, Bg bg) {
  // Ridge tops per column in 1/16 px.
  int16_t top[MAX_RIDGES][WALLPAPER_MAX_SIDE];
  float toArt = 320.0f / w, toScreen = (float)h / 240.0f;
  Rgb col[MAX_RIDGES];
  for (int i = 0; i < n; i++) {
    col[i] = hex(ridges[i].color);
    for (int x = 0; x < w; x++) top[i][x] = (int16_t)(ridgeY(ridges[i], (x + 0.5f) * toArt) * toScreen * 16.0f);
  }
  for (int y = 0; y < h; y++) {
    Rgb row = bg(y);
    for (int x = 0; x < w; x++) {
      Rgb c = row;
      for (int i = 0; i < n; i++) {
        // coverage of this pixel row by the area below the ridge
        float cov = clamp01((float)((y + 1) * 16 - top[i][x]) / 16.0f);
        if (cov > 0.0f) c = mix(c, col[i], cov);
      }
      px[y * w + x] = packAt(c, x, y);
    }
  }
}

void drawDusk(uint16_t* px, int w, int h) {
  // Quadratic chains from the mockup, raised to cubics (c = p + 2/3 (q - p)).
  static const float FAR_HILL[] = {0, 190,     40, 170,        80, 166.667f,    120, 180,
                                   160, 193.333f, 200, 190,     240, 170,
                                   280, 150,     306.667f, 151.667f, 320, 175};
  static const float NEAR_HILL[] = {0, 210,         53.333f, 193.333f, 106.667f, 191.667f, 160, 205,
                                    213.333f, 218.333f, 266.667f, 216.667f, 320, 200};
  static const Ridge RIDGES[] = {{FAR_HILL, 3, 0x3A2459}, {NEAR_HILL, 2, 0x24163A}};
  static const float STOP[] = {0.0f, 0.55f, 0.85f, 1.0f};
  static const uint32_t SKY[] = {0x1B1F4A, 0x6A3E8C, 0xE5811F, 0xF2B45A};
  drawRidges(px, w, h, RIDGES, 2, [h](int y) {
    float t = (y + 0.5f) / h;
    int i = 0;
    while (i < 2 && t > STOP[i + 1]) i++;
    return mix(hex(SKY[i]), hex(SKY[i + 1]), clamp01((t - STOP[i]) / (STOP[i + 1] - STOP[i])));
  });
}

void drawWaves(uint16_t* px, int w, int h) {
  static const float BACK[] = {0, 120, 80, 90, 160, 150, 320, 110};
  static const float MID[] = {0, 160, 90, 130, 200, 190, 320, 150};
  static const float FRONT[] = {0, 200, 100, 175, 220, 225, 320, 190};
  static const Ridge RIDGES[] = {{BACK, 1, 0x11545F}, {MID, 1, 0x1696A8}, {FRONT, 1, 0x5FD3C6}};
  const Rgb bg = hex(0x0E3B47);
  drawRidges(px, w, h, RIDGES, 3, [bg](int) { return bg; });
}

struct Node {
  float x, y, r;
};

float segDist(float px, float py, float ax, float ay, float bx, float by) {
  float vx = bx - ax, vy = by - ay;
  float t = clamp01(((px - ax) * vx + (py - ay) * vy) / (vx * vx + vy * vy));
  float dx = px - (ax + vx * t), dy = py - (ay + vy * t);
  return sqrtf(dx * dx + dy * dy);
}

void drawMesh(uint16_t* px, int w, int h) {
  static const Node NODES[] = {{40, 60, 3},    {120, 40, 4},  {210, 80, 3},  {280, 50, 2.5f},
                               {150, 130, 4},  {230, 150, 3}, {60, 150, 2.5f}, {290, 190, 3}};
  static const uint8_t LINKS[][2] = {{0, 1}, {1, 2}, {2, 3}, {1, 4}, {4, 5}, {2, 5}, {6, 4}, {5, 7}, {6, 0}};
  const Rgb inner = hex(0x1E3358), outer = hex(0x0B0F1A), ink = hex(0x6EA8FE);
  float cx = 0.70f * w, cy = 0.30f * h;
  float inv = 1.0f / (0.70f * farthestCorner(cx, cy, w, h));
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
      px[y * w + x] = packAt(mix(inner, outer, clamp01(sqrtf(dx * dx + dy * dy) * inv)), x, y);
    }
  }
  float sx = (float)w / 320.0f, sy = (float)h / 240.0f;
  for (const auto& l : LINKS) {
    float ax = NODES[l[0]].x * sx, ay = NODES[l[0]].y * sy;
    float bx = NODES[l[1]].x * sx, by = NODES[l[1]].y * sy;
    int x0 = (int)(ax < bx ? ax : bx) - 1, x1 = (int)(ax > bx ? ax : bx) + 1;
    int y0 = (int)(ay < by ? ay : by) - 1, y1 = (int)(ay > by ? ay : by) + 1;
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < h; y++)
      for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < w; x++) {
        float cov = clamp01(1.0f - segDist(x + 0.5f, y + 0.5f, ax, ay, bx, by));
        if (cov > 0.0f) blendAt(px, w, x, y, ink, cov * 0.35f);
      }
  }
  for (const auto& n : NODES) {
    float nx = n.x * sx, ny = n.y * sy;
    int r = (int)n.r + 2;
    for (int y = (int)ny - r; y <= (int)ny + r; y++)
      for (int x = (int)nx - r; x <= (int)nx + r; x++) {
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        float dx = x + 0.5f - nx, dy = y + 0.5f - ny;
        float cov = clamp01(n.r + 0.5f - sqrtf(dx * dx + dy * dy));
        if (cov > 0.0f) blendAt(px, w, x, y, ink, cov);
      }
  }
}

inline void split(uint16_t px, int& r, int& g, int& b) {
  uint16_t v = (uint16_t)((px >> 8) | (px << 8));
  r = v >> 11;
  g = (v >> 5) & 63;
  b = v & 31;
}

const int MAX_RADIUS = 32;

// One sliding-window pass over n samples. in and out may not alias: the
// window still reads samples behind the one being written. Exact division
// keeps a flat area exactly flat.
void boxLine(const uint16_t* in, uint16_t* out, int outStep, int n, int r) {
  uint32_t sum = 0;
  for (int k = -r; k <= r; k++) sum += in[k < 0 ? 0 : k >= n ? n - 1 : k];
  uint32_t div = (uint32_t)(2 * r + 1);
  for (int i = 0; i < n; i++) {
    out[i * outStep] = (uint16_t)((sum + (uint32_t)r) / div);
    sum -= in[i - r < 0 ? 0 : i - r];
    sum += in[i + r + 1 >= n ? n - 1 : i + r + 1];
  }
}

void boxPlane(uint16_t* p, int w, int h, int r, uint16_t* line) {
  for (int y = 0; y < h; y++) {
    memcpy(line, p + y * w, (size_t)w * 2);
    boxLine(line, p + y * w, 1, w, r);
  }
  for (int x = 0; x < w; x++) {
    for (int y = 0; y < h; y++) line[y] = p[y * w + x];
    boxLine(line, p + x, w, h, r);
  }
}

}  // namespace

const char* wallpaperName(WallpaperChoice c) {
  static const char* const NAMES[WALLPAPER_CHOICES] = {"None", "Aurora", "Dusk", "Mesh", "Waves", "Custom"};
  int i = (int)c;
  return i < WALLPAPER_CHOICES ? NAMES[i] : NAMES[(int)WALLPAPER_DEFAULT];
}

WallpaperChoice wallpaperFromIndex(int i) {
  return i >= 0 && i < WALLPAPER_CHOICES ? (WallpaperChoice)i : WALLPAPER_DEFAULT;
}

void wallUnpack(uint16_t px, uint8_t& r, uint8_t& g, uint8_t& b) {
  int r5, g6, b5;
  split(px, r5, g6, b5);
  r = (uint8_t)((r5 << 3) | (r5 >> 2));
  g = (uint8_t)((g6 << 2) | (g6 >> 4));
  b = (uint8_t)((b5 << 3) | (b5 >> 2));
}

bool drawWallpaperPreset(WallpaperChoice c, uint16_t* px, int w, int h) {
  if (px == nullptr || w <= 0 || h <= 0 || w > WALLPAPER_MAX_SIDE || h > WALLPAPER_MAX_SIDE) return false;
  switch (c) {
    case WallpaperChoice::Aurora: drawAurora(px, w, h); return true;
    case WallpaperChoice::Dusk: drawDusk(px, w, h); return true;
    case WallpaperChoice::Mesh: drawMesh(px, w, h); return true;
    case WallpaperChoice::Waves: drawWaves(px, w, h); return true;
    default: return false;
  }
}

void blurWallpaper(const uint16_t* src, uint16_t* dst, uint16_t* work, int w, int h, int radius, int passes,
                   uint32_t tint, uint8_t tintAlpha) {
  if (src == nullptr || dst == nullptr || work == nullptr || src == dst) return;
  if (w <= 0 || h <= 0 || w > WALLPAPER_MAX_SIDE || h > WALLPAPER_MAX_SIDE) return;
  int r = radius < 1 ? 1 : radius > MAX_RADIUS ? MAX_RADIUS : radius;
  const int n = w * h;
  // The passes run on 565 channel values with 8 fraction bits. Rounding back
  // to 565 between passes left flat bands a dither could not hide.
  uint16_t* plane[3] = {work, work + n, work + 2 * n};
  for (int i = 0; i < n; i++) {
    int cr, cg, cb;
    split(src[i], cr, cg, cb);
    plane[0][i] = (uint16_t)(cr << 8);
    plane[1][i] = (uint16_t)(cg << 8);
    plane[2][i] = (uint16_t)(cb << 8);
  }
  uint16_t line[WALLPAPER_MAX_SIDE];
  for (int p = 0; p < (passes < 1 ? 1 : passes); p++)
    for (int c = 0; c < 3; c++) boxPlane(plane[c], w, h, r, line);
  const uint32_t a = tintAlpha, keep = 255 - tintAlpha;
  const uint32_t tr = ((tint >> 16) & 0xFF) * 31 * 256 / 255 * a;
  const uint32_t tg = ((tint >> 8) & 0xFF) * 63 * 256 / 255 * a;
  const uint32_t tb = (tint & 0xFF) * 31 * 256 / 255 * a;
  for (int y = 0; y < h; y++) {
    for (int x = 0; x < w; x++) {
      int i = y * w + x;
      // Ordered dither rounds up with probability equal to the fraction;
      // a whole value never moves.
      uint32_t t = BAYER[y & 3][x & 3] * 16u + 8u;
      uint32_t vr = ((plane[0][i] * keep + tr + 127) / 255 + t) >> 8;
      uint32_t vg = ((plane[1][i] * keep + tg + 127) / 255 + t) >> 8;
      uint32_t vb = ((plane[2][i] * keep + tb + 127) / 255 + t) >> 8;
      uint16_t v = (uint16_t)(((vr > 31 ? 31 : vr) << 11) | ((vg > 63 ? 63 : vg) << 5) | (vb > 31 ? 31 : vb));
      dst[i] = (uint16_t)((v >> 8) | (v << 8));
    }
  }
}

// Fractions of the height the shade spans at the top and bottom.
static const float SHADE_TOP_END = 0.45f, SHADE_BOTTOM_START = 0.65f;
// Past this a photo turns into a wash of black or white.
static const float SHADE_MAX = 0.6f;
static const float SHADE_STEP = 0.02f;
static const float INK_TARGET = 4.5f;
// The status bar and the dock sit where the shade is still past this share
// of its edge strength; the planner judges contrast there.
static const float SHADE_TEXT_SHARE = 0.7f;

static float linear(float v) {
  v /= 255.0f;
  return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

static float rgbLuminance(uint32_t c) {
  return 0.2126f * linear((float)((c >> 16) & 0xFF)) + 0.7152f * linear((float)((c >> 8) & 0xFF)) +
         0.0722f * linear((float)(c & 0xFF));
}

// An 8-bit gray read as relative luminance: the percentiles below are of
// gamma luma, which is close enough to pick between two inks.
static float grayLuminance(int v) { return linear((float)v); }

static float contrast(float a, float b) { return a > b ? (a + 0.05f) / (b + 0.05f) : (b + 0.05f) / (a + 0.05f); }

// The darkest and brightest tenth's luma, sampling every second pixel.
static bool lumaSpread(const uint16_t* px, int w, int h, int x0, int y0, int x1, int y1, int& lo, int& hi) {
  if (x0 < 0) x0 = 0;
  if (y0 < 0) y0 = 0;
  if (x1 > w) x1 = w;
  if (y1 > h) y1 = h;
  if (px == nullptr || x0 >= x1 || y0 >= y1) return false;
  uint32_t hist[256] = {};
  uint32_t n = 0;
  for (int y = y0; y < y1; y += 2)
    for (int x = x0; x < x1; x += 2) {
      uint8_t r, g, b;
      wallUnpack(px[y * w + x], r, g, b);
      hist[(54 * r + 183 * g + 19 * b) >> 8]++;
      n++;
    }
  uint32_t tenth = n / 10, seen = 0;
  lo = 0;
  while (lo < 255 && seen + hist[lo] <= tenth) seen += hist[lo++];
  seen = 0;
  hi = 255;
  while (hi > 0 && seen + hist[hi] <= tenth) seen += hist[hi--];
  return true;
}

static WallInk pickInk(int lo, int hi, float light, float dark) {
  return contrast(grayLuminance(lo), dark) > contrast(light, grayLuminance(hi)) ? WallInk::Dark : WallInk::Light;
}

WallInk wallpaperInk(const uint16_t* px, int w, int h, int x0, int y0, int x1, int y1, WallInks inks) {
  int lo, hi;
  if (!lumaSpread(px, w, h, x0, y0, x1, y1, lo, hi)) return WallInk::Light;
  return pickInk(lo, hi, rgbLuminance(inks.light), rgbLuminance(inks.dark));
}

static void planEdge(const uint16_t* px, int w, int h, int y0, int y1, float base, float light, float dark,
                     WallInk& ink, float& a) {
  int lo, hi;
  ink = WallInk::Light;
  a = base;
  if (!lumaSpread(px, w, h, 0, y0, w, y1, lo, hi)) return;
  ink = pickInk(lo, hi, light, dark);
  for (; a < SHADE_MAX; a += SHADE_STEP) {
    float k = a * SHADE_TEXT_SHARE;
    float c = ink == WallInk::Light ? contrast(light, grayLuminance((int)(hi * (1.0f - k))))
                                    : contrast(grayLuminance((int)(lo + (255 - lo) * k)), dark);
    if (c >= INK_TARGET) return;
  }
  a = SHADE_MAX;
}

WallShade planWallpaperShade(const uint16_t* px, int w, int h, WallInks inks) {
  WallShade s = WALL_SHADE_DEFAULT;
  if (px == nullptr || w <= 0 || h <= 0) return s;
  float light = rgbLuminance(inks.light), dark = rgbLuminance(inks.dark);
  // The rows where the shade is past SHADE_TEXT_SHARE of its edge.
  int topEnd = (int)(h * SHADE_TOP_END * (1.0f - SHADE_TEXT_SHARE) + 0.5f);
  int bottomStart = h - (int)(h * (1.0f - SHADE_BOTTOM_START) * (1.0f - SHADE_TEXT_SHARE) + 0.5f);
  planEdge(px, w, h, 0, topEnd, WALL_SHADE_DEFAULT.topA, light, dark, s.top, s.topA);
  planEdge(px, w, h, bottomStart, h, WALL_SHADE_DEFAULT.bottomA, light, dark, s.bottom, s.bottomA);
  return s;
}

void shadeWallpaper(uint16_t* px, int w, int h, const WallShade& s) {
  if (px == nullptr || w <= 0 || h <= 0) return;
  for (int y = 0; y < h; y++) {
    float t = (y + 0.5f) / h;
    float a = 0.0f;
    bool white = false;
    if (t < SHADE_TOP_END) {
      a = s.topA * (1.0f - t / SHADE_TOP_END);
      white = s.top == WallInk::Dark;
    } else if (t > SHADE_BOTTOM_START) {
      a = s.bottomA * (t - SHADE_BOTTOM_START) / (1.0f - SHADE_BOTTOM_START);
      white = s.bottom == WallInk::Dark;
    }
    uint32_t keep = (uint32_t)((1.0f - a) * 256.0f + 0.5f);
    if (keep >= 256) continue;
    // Toward white adds the rest of the way to full, per channel width.
    uint32_t give = white ? 256 - keep : 0;
    uint16_t* row = px + y * w;
    for (int x = 0; x < w; x++) {
      int r, g, b;
      split(row[x], r, g, b);
      uint32_t d = BAYER[y & 3][x & 3] * 16u + 8u;
      uint32_t vr = (r * keep + 31 * give + d) >> 8, vg = (g * keep + 63 * give + d) >> 8;
      uint32_t vb = (b * keep + 31 * give + d) >> 8;
      uint16_t v = (uint16_t)(((vr > 31 ? 31 : vr) << 11) | ((vg > 63 ? 63 : vg) << 5) | (vb > 31 ? 31 : vb));
      row[x] = (uint16_t)((v >> 8) | (v << 8));
    }
  }
}

const char* customWallpaperPath(bool portrait) {
  return portrait ? "/mishmesh/wallpaper/custom-p.bin" : "/mishmesh/wallpaper/custom-l.bin";
}

const char* customWallpaperTmpPath(bool portrait) {
  return portrait ? "/mishmesh/wallpaper/custom-p.tmp" : "/mishmesh/wallpaper/custom-l.tmp";
}

bool customWallpaperSizeOk(int32_t bytes, int w, int h) {
  return w > 0 && h > 0 && w <= WALLPAPER_MAX_SIDE && h <= WALLPAPER_MAX_SIDE && bytes == (int32_t)w * h * 2;
}

bool hasCustomWallpaper(SdCard* sd, int w, int h) {
  if (sd == nullptr || !sd->mount()) return false;
  int f = sd->openRead(customWallpaperPath(h > w));
  if (f < 0) return false;
  bool ok = customWallpaperSizeOk(sd->size(f), w, h);
  sd->close(f);
  return ok;
}

bool loadCustomWallpaper(SdCard* sd, uint16_t* px, int w, int h) {
  if (sd == nullptr || px == nullptr || !sd->mount()) return false;
  int f = sd->openRead(customWallpaperPath(h > w));
  if (f < 0) return false;
  bool ok = customWallpaperSizeOk(sd->size(f), w, h);
  uint8_t* dst = (uint8_t*)px;
  int32_t left = (int32_t)w * h * 2;
  while (ok && left > 0) {
    int n = sd->read(f, dst, left > 4096 ? 4096 : (int)left);
    if (n <= 0) {
      ok = false;
      break;
    }
    dst += n;
    left -= n;
  }
  sd->close(f);
  return ok;
}

bool loadCustomThumbnail(SdCard* sd, uint16_t* px, int tw, int th, int w, int h, uint32_t* scratch) {
  if (px == nullptr || scratch == nullptr || tw <= 0 || th <= 0 || tw > WALLPAPER_THUMB_MAX_SIDE || th > WALLPAPER_THUMB_MAX_SIDE ||
      tw > w || th > h || w > WALLPAPER_MAX_SIDE || h > WALLPAPER_MAX_SIDE)
    return false;
  if (sd == nullptr || !sd->mount()) return false;
  int f = sd->openRead(customWallpaperPath(h > w));
  if (f < 0) return false;
  bool ok = customWallpaperSizeOk(sd->size(f), w, h);
  uint16_t* row = (uint16_t*)scratch;
  uint32_t(*acc)[3] = (uint32_t(*)[3])(scratch + WALLPAPER_MAX_SIDE / 2);
  memset(acc, 0, sizeof(uint32_t) * 3 * WALLPAPER_THUMB_MAX_SIDE);
  int bandRows = 0;
  for (int y = 0; ok && y < h; y++) {
    uint8_t* dst = (uint8_t*)row;
    int left = w * 2;
    while (left > 0) {
      int n = sd->read(f, dst, left);
      if (n <= 0) break;
      dst += n;
      left -= n;
    }
    if (left > 0) {
      ok = false;
      break;
    }
    for (int tx = 0; tx < tw; tx++)
      for (int x = tx * w / tw; x < (tx + 1) * w / tw; x++) {
        int r, g, b;
        split(row[x], r, g, b);
        acc[tx][0] += r;
        acc[tx][1] += g;
        acc[tx][2] += b;
      }
    bandRows++;
    int ty = y * th / h;
    if (y + 1 < h && (y + 1) * th / h == ty) continue;
    for (int tx = 0; tx < tw; tx++) {
      uint32_t n = (uint32_t)bandRows * ((tx + 1) * w / tw - tx * w / tw);
      uint16_t v = (uint16_t)(((acc[tx][0] + n / 2) / n << 11) | ((acc[tx][1] + n / 2) / n << 5) |
                              ((acc[tx][2] + n / 2) / n));
      px[ty * tw + tx] = (uint16_t)((v >> 8) | (v << 8));
    }
    memset(acc, 0, sizeof(uint32_t) * 3 * WALLPAPER_THUMB_MAX_SIDE);
    bandRows = 0;
  }
  sd->close(f);
  return ok;
}

}  // namespace mishmesh
