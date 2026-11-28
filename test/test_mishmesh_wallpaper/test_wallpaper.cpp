#include <gtest/gtest.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <string.h>
#include <mishmesh/core/SdCard.h>
#include <mishmesh/core/WallpaperArt.h>
#include <mishmesh/core/WallpaperUpload.h>

using namespace mishmesh;

namespace {

struct MemCard : SdCard {
  bool inserted = true;
  std::map<std::string, std::vector<uint8_t>> files;
  struct Open {
    std::string path;
    size_t pos;
    bool used;
  } open[2] = {};

  SdState state() const override { return inserted ? SdState::Ready : SdState::NoCard; }
  bool mount() override { return inserted; }
  uint64_t totalBytes() override { return 1 << 20; }
  uint64_t usedBytes() override { return 0; }
  bool exists(const char* p) override { return files.count(p) > 0; }
  bool mkdir(const char*) override { return true; }
  int slot(const char* p) {
    for (int i = 0; i < 2; i++)
      if (!open[i].used) {
        open[i] = {p, 0, true};
        return i;
      }
    return -1;
  }
  int openRead(const char* p) override { return exists(p) ? slot(p) : -1; }
  int openWrite(const char* p) override {
    files[p].clear();
    return slot(p);
  }
  int32_t size(int f) override { return (int32_t)files[open[f].path].size(); }
  int read(int f, void* dst, int n) override {
    auto& d = files[open[f].path];
    int k = (int)std::min<size_t>(n, d.size() - open[f].pos);
    memcpy(dst, d.data() + open[f].pos, k);
    open[f].pos += k;
    return k;
  }
  int write(int f, const void* src, int n) override {
    auto& d = files[open[f].path];
    d.insert(d.end(), (const uint8_t*)src, (const uint8_t*)src + n);
    return n;
  }
  void close(int f) override { open[f].used = false; }
  bool rename(const char* a, const char* b) override {
    files[b] = files[a];
    files.erase(a);
    return true;
  }
  bool remove(const char* p) override { return files.erase(p) > 0; }
};

std::vector<uint16_t> image(int w, int h, uint16_t fill) { return std::vector<uint16_t>((size_t)w * h, fill); }

uint16_t* work() {
  static std::vector<uint16_t> w(WALLPAPER_BLUR_WORK);
  return w.data();
}

uint32_t checksum(const std::vector<uint16_t>& v) {
  uint32_t c = 2166136261u;
  for (uint16_t p : v) c = (c ^ p) * 16777619u;
  return c;
}

}  // namespace

TEST(WallpaperPack, PanelByteOrder) {
  uint16_t px = wallPack(0xFF, 0x00, 0x00);
  const uint8_t* b = (const uint8_t*)&px;
  EXPECT_EQ(b[0], 0xF8);   // high byte first: RRRRRGGG
  EXPECT_EQ(b[1], 0x00);
  uint8_t r, g, bl;
  wallUnpack(wallPack(0x10, 0x18, 0x30), r, g, bl);
  EXPECT_EQ(r, 0x10);
  EXPECT_EQ(g, 0x18);
  EXPECT_EQ(bl, 0x31);   // 5 bits refilled from the top
}

TEST(WallpaperChoices, IndexAndNames) {
  EXPECT_EQ(wallpaperFromIndex(0), WallpaperChoice::None);
  EXPECT_EQ(wallpaperFromIndex(5), WallpaperChoice::Custom);
  EXPECT_EQ(wallpaperFromIndex(6), WALLPAPER_DEFAULT);
  EXPECT_EQ(wallpaperFromIndex(-1), WALLPAPER_DEFAULT);
  EXPECT_STREQ(wallpaperName(WallpaperChoice::Dusk), "Dusk");
  EXPECT_EQ(WALLPAPER_DEFAULT, WallpaperChoice::Aurora);
}

TEST(WallpaperBlur, UniformStaysUniform) {
  uint16_t c = wallPack(0x40, 0x80, 0xC0);
  auto src = image(320, 240, c), dst = image(320, 240, 0);
  blurWallpaper(src.data(), dst.data(), work(), 320, 240, 10, 2, 0, 0);
  for (uint16_t p : dst) ASSERT_EQ(p, c);
}

TEST(WallpaperBlur, EdgesAreClampedNotDarkened) {
  // A white frame around black: clamping keeps the border white-ish, where
  // zero padding would pull it halfway to black.
  const int W = 40, H = 30;
  auto src = image(W, H, wallPack(0, 0, 0));
  for (int x = 0; x < W; x++) src[x] = src[(H - 1) * W + x] = wallPack(255, 255, 255);
  for (int y = 0; y < H; y++) src[y * W] = src[y * W + W - 1] = wallPack(255, 255, 255);
  auto dst = image(W, H, 0);
  blurWallpaper(src.data(), dst.data(), work(), W, H, 3, 1, 0, 0);
  uint8_t r, g, b;
  wallUnpack(dst[0], r, g, b);
  EXPECT_GT(r, 120);   // corner: 4 of 7 by 4 of 7 samples white
  wallUnpack(dst[(H / 2) * W + W / 2], r, g, b);
  EXPECT_EQ(r, 0);
}

TEST(WallpaperBlur, SpreadsAndKeepsSource) {
  const int W = 64, H = 48;
  auto src = image(W, H, wallPack(0, 0, 0));
  src[24 * W + 32] = wallPack(255, 255, 255);
  auto copy = src;
  auto dst = image(W, H, 0);
  blurWallpaper(src.data(), dst.data(), work(), W, H, 1, 1, 0, 0);
  EXPECT_EQ(src, copy);
  int lit = 0;
  for (uint16_t p : dst) lit += p != 0;
  EXPECT_EQ(lit, 9);   // 3x3 box
}

TEST(WallpaperBlur, TintIsBakedIn) {
  auto src = image(32, 32, wallPack(0, 0, 0)), dst = image(32, 32, 0);
  blurWallpaper(src.data(), dst.data(), work(), 32, 32, 4, 2, 0xFFFFFF, 255);
  for (uint16_t p : dst) ASSERT_EQ(p, wallPack(255, 255, 255));
  blurWallpaper(src.data(), dst.data(), work(), 32, 32, 4, 2, 0xFFFFFF, 128);
  uint8_t r, g, b;
  wallUnpack(dst[100], r, g, b);
  EXPECT_NEAR(r, 128, 10);
  EXPECT_NEAR(g, 128, 10);
}

TEST(WallpaperBlur, GradientHasNoBands) {
  // A dithered red ramp across all 32 levels. Rounding to 565 between passes
  // turned this into ~10 px steps, which shows as equal neighbouring blocks.
  static const uint8_t B[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const int W = 320, H = 32;
  auto src = image(W, H, 0), dst = image(W, H, 0);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int v = x * 255 / (W - 1) + (B[y & 3][x & 3] >> 1);
      src[y * W + x] = wallPack((uint8_t)std::min(v, 255), 0, 0);
    }
  blurWallpaper(src.data(), dst.data(), work(), W, H, 10, 2, 0, 0);
  double prev = -1;
  for (int bx = 40; bx < W - 40; bx += 4) {
    double sum = 0;
    for (int y = 12; y < 16; y++)
      for (int x = bx; x < bx + 4; x++) {
        uint8_t r, g, b;
        wallUnpack(dst[y * W + x], r, g, b);
        sum += r;
      }
    ASSERT_GT(sum / 16, prev) << "flat run at x " << bx;
    prev = sum / 16;
  }
}

TEST(WallpaperBlur, RejectsAliasAndOversize) {
  auto a = image(8, 8, 0x1234);
  blurWallpaper(a.data(), a.data(), work(), 8, 8, 2, 1, 0, 0);
  EXPECT_EQ(a[0], 0x1234);
  auto big = image(400, 10, 0x1234), out = image(400, 10, 0);
  blurWallpaper(big.data(), out.data(), work(), 400, 10, 2, 1, 0, 0);
  EXPECT_EQ(out[0], 0);
}

TEST(WallpaperPresets, DrawEveryPresetBothWaysInBounds) {
  const WallpaperChoice presets[] = {WallpaperChoice::Aurora, WallpaperChoice::Dusk, WallpaperChoice::Mesh,
                                     WallpaperChoice::Waves};
  const int sizes[][2] = {{320, 240}, {240, 320}};
  for (auto c : presets)
    for (auto& s : sizes) {
      const int W = s[0], H = s[1];
      // guard pixels each side catch a write past either end
      std::vector<uint16_t> buf((size_t)W * H + 64, 0xA5A5);
      ASSERT_TRUE(drawWallpaperPreset(c, buf.data() + 32, W, H));
      for (int i = 0; i < 32; i++) {
        ASSERT_EQ(buf[i], 0xA5A5) << wallpaperName(c);
        ASSERT_EQ(buf[buf.size() - 1 - i], 0xA5A5) << wallpaperName(c);
      }
      std::vector<uint16_t> again((size_t)W * H, 0);
      drawWallpaperPreset(c, again.data(), W, H);
      EXPECT_TRUE(std::equal(again.begin(), again.end(), buf.begin() + 32)) << wallpaperName(c);
    }
}

TEST(WallpaperPresets, LooksDiffer) {
  std::vector<uint32_t> sums;
  for (int i = 1; i <= 4; i++) {
    auto v = image(320, 240, 0);
    drawWallpaperPreset((WallpaperChoice)i, v.data(), 320, 240);
    sums.push_back(checksum(v));
  }
  for (size_t i = 0; i < sums.size(); i++)
    for (size_t j = i + 1; j < sums.size(); j++) EXPECT_NE(sums[i], sums[j]);
}

TEST(WallpaperPresets, DuskSkyGoesWarmDownwardAndHillsAreDark) {
  auto v = image(320, 240, 0);
  drawWallpaperPreset(WallpaperChoice::Dusk, v.data(), 320, 240);
  uint8_t r0, g0, b0, r1, g1, b1, r2, g2, b2;
  wallUnpack(v[2 * 320 + 160], r0, g0, b0);     // top of the sky: navy
  wallUnpack(v[160 * 320 + 4], r1, g1, b1);     // low sky above the hills: orange
  wallUnpack(v[235 * 320 + 160], r2, g2, b2);   // the near hill
  EXPECT_LT(r0, 60);
  EXPECT_GT(b0, r0);
  EXPECT_GT(r1, 150);
  EXPECT_LT(r2, 60);
}

TEST(WallpaperPresets, NoneAndCustomAreNotDrawn) {
  auto v = image(16, 16, 0x7777);
  EXPECT_FALSE(drawWallpaperPreset(WallpaperChoice::None, v.data(), 16, 16));
  EXPECT_FALSE(drawWallpaperPreset(WallpaperChoice::Custom, v.data(), 16, 16));
  EXPECT_EQ(v[0], 0x7777);
}

TEST(WallpaperCustom, SizeValidation) {
  EXPECT_TRUE(customWallpaperSizeOk(320 * 240 * 2, 320, 240));
  EXPECT_TRUE(customWallpaperSizeOk(240 * 320 * 2, 240, 320));
  EXPECT_FALSE(customWallpaperSizeOk(320 * 240 * 2 - 1, 320, 240));
  EXPECT_FALSE(customWallpaperSizeOk(320 * 240 * 2 + 2, 320, 240));
  EXPECT_FALSE(customWallpaperSizeOk(0, 320, 240));
  EXPECT_FALSE(customWallpaperSizeOk(-1, 320, 240));
}

TEST(WallpaperCustom, LoadsTheOrientationsFile) {
  MemCard sd;
  std::vector<uint8_t> land(320 * 240 * 2), port(240 * 320 * 2);
  for (size_t i = 0; i < land.size(); i++) land[i] = (uint8_t)i;
  for (size_t i = 0; i < port.size(); i++) port[i] = (uint8_t)(i * 3);
  sd.files[customWallpaperPath(false)] = land;
  sd.files[customWallpaperPath(true)] = port;
  auto v = image(320, 240, 0);
  ASSERT_TRUE(loadCustomWallpaper(&sd, v.data(), 320, 240));
  EXPECT_EQ(memcmp(v.data(), land.data(), land.size()), 0);
  ASSERT_TRUE(loadCustomWallpaper(&sd, v.data(), 240, 320));
  EXPECT_EQ(memcmp(v.data(), port.data(), port.size()), 0);
  EXPECT_FALSE(sd.open[0].used);   // closed again
}

TEST(WallpaperCustom, RejectsMissingWrongSizeOrNoCard) {
  MemCard sd;
  auto v = image(320, 240, 0);
  EXPECT_FALSE(loadCustomWallpaper(nullptr, v.data(), 320, 240));
  EXPECT_FALSE(loadCustomWallpaper(&sd, v.data(), 320, 240));
  sd.files[customWallpaperPath(false)] = std::vector<uint8_t>(1000, 1);
  EXPECT_FALSE(loadCustomWallpaper(&sd, v.data(), 320, 240));
  EXPECT_EQ(v[0], 0);   // a wrong size is not read at all
  sd.files[customWallpaperPath(false)] = std::vector<uint8_t>(320 * 240 * 2, 1);
  sd.inserted = false;
  EXPECT_FALSE(loadCustomWallpaper(&sd, v.data(), 320, 240));
}

TEST(WallpaperCustom, PathsStayInTheWallpaperFolder) {
  EXPECT_STREQ(customWallpaperPath(false), "/mishmesh/wallpaper/custom-l.bin");
  EXPECT_STREQ(customWallpaperPath(true), "/mishmesh/wallpaper/custom-p.bin");
  EXPECT_STRNE(customWallpaperTmpPath(true), customWallpaperPath(true));
}

TEST(WallpaperShade, DarkensTheEdgesOnly) {
  const int W = 32, H = 100;
  uint16_t c = wallPack(0xC0, 0xC0, 0xC0);
  auto v = image(W, H, c);
  shadeWallpaper(v.data(), W, H);
  auto rowMean = [&](int y) {
    uint32_t s = 0;
    for (int x = 0; x < W; x++) {
      uint8_t r, g, b;
      wallUnpack(v[y * W + x], r, g, b);
      s += r;
    }
    return s / W;
  };
  for (int y = 46; y < 65; y++)
    for (int x = 0; x < W; x++) ASSERT_EQ(v[y * W + x], c) << "row " << y;
  EXPECT_LT(rowMean(0), 0xC6u * 80 / 100);
  EXPECT_LT(rowMean(H - 1), 0xC6u * 78 / 100);
  // Darker toward each edge, judged over whole 4-row dither cycles; never
  // lighter than the source.
  auto band = [&](int y0) { return rowMean(y0) + rowMean(y0 + 1) + rowMean(y0 + 2) + rowMean(y0 + 3); };
  for (int y = 4; y + 4 <= 44; y += 4) EXPECT_LE(band(y - 4), band(y)) << "rows " << y;
  for (int y = 68; y + 4 <= H; y += 4) EXPECT_LE(band(y), band(y - 4)) << "rows " << y;
  uint8_t r0, g0, b0;
  wallUnpack(c, r0, g0, b0);
  for (int y = 0; y < H; y++) EXPECT_LE(rowMean(y), (uint32_t)r0);
}

static const WallInks INKS = {0xF4F6FA, 0x14171F};

TEST(WallpaperInk, FollowsTheBackground) {
  const int W = 40, H = 30;
  auto white = image(W, H, wallPack(0xF0, 0xF0, 0xF0));
  auto black = image(W, H, wallPack(0x10, 0x10, 0x10));
  EXPECT_EQ(wallpaperInk(white.data(), W, H, 0, 0, W, H, INKS), WallInk::Dark);
  EXPECT_EQ(wallpaperInk(black.data(), W, H, 0, 0, W, H, INKS), WallInk::Light);
  // Saturated yellow is bright though no channel is white.
  auto yellow = image(W, H, wallPack(0xF0, 0xD0, 0x20));
  EXPECT_EQ(wallpaperInk(yellow.data(), W, H, 0, 0, W, H, INKS), WallInk::Dark);
}

TEST(WallpaperInk, JudgesOnlyTheRect) {
  const int W = 40, H = 30;
  auto v = image(W, H, wallPack(0x10, 0x10, 0x10));
  for (int y = 0; y < H; y++)
    for (int x = 20; x < W; x++) v[y * W + x] = wallPack(0xF0, 0xF0, 0xF0);
  EXPECT_EQ(wallpaperInk(v.data(), W, H, 0, 0, 20, H, INKS), WallInk::Light);
  EXPECT_EQ(wallpaperInk(v.data(), W, H, 20, 0, W, H, INKS), WallInk::Dark);
  // Clipped, and an empty or missing picture falls back to light.
  EXPECT_EQ(wallpaperInk(v.data(), W, H, 30, -5, W + 50, H + 5, INKS), WallInk::Dark);
  EXPECT_EQ(wallpaperInk(v.data(), W, H, W, 0, W + 9, H, INKS), WallInk::Light);
  EXPECT_EQ(wallpaperInk(nullptr, W, H, 0, 0, W, H, INKS), WallInk::Light);
}

TEST(WallpaperInk, AFewBrightPixelsDoNotFlipIt) {
  const int W = 40, H = 40;
  auto v = image(W, H, wallPack(0x10, 0x10, 0x10));
  // About 5% white, scattered, on the sampled grid.
  for (int i = 0; i < W * H; i += 20) v[i] = wallPack(0xFF, 0xFF, 0xFF);
  EXPECT_EQ(wallpaperInk(v.data(), W, H, 0, 0, W, H, INKS), WallInk::Light);
}

TEST(WallpaperShade, PlanKeepsTheDefaultOnADarkPicture) {
  const int W = 32, H = 100;
  auto v = image(W, H, wallPack(0x10, 0x14, 0x20));
  WallShade s = planWallpaperShade(v.data(), W, H, INKS);
  EXPECT_EQ(s.top, WallInk::Light);
  EXPECT_EQ(s.bottom, WallInk::Light);
  EXPECT_FLOAT_EQ(s.topA, WALL_SHADE_DEFAULT.topA);
  EXPECT_FLOAT_EQ(s.bottomA, WALL_SHADE_DEFAULT.bottomA);
}

TEST(WallpaperShade, PlanPicksEachEdgeOnItsOwn) {
  const int W = 32, H = 100;
  auto v = image(W, H, wallPack(0x10, 0x10, 0x10));
  for (int i = 0; i < W * 50; i++) v[i] = wallPack(0xF0, 0xF0, 0xF0);
  WallShade s = planWallpaperShade(v.data(), W, H, INKS);
  EXPECT_EQ(s.top, WallInk::Dark);
  EXPECT_EQ(s.bottom, WallInk::Light);
}

static std::vector<uint16_t> stripes(int w, int h, uint8_t light) {
  auto v = image(w, h, wallPack(0x00, 0x00, 0x00));
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      if ((x / 4) & 1) v[y * w + x] = wallPack(light, light, light);
  return v;
}

TEST(WallpaperShade, PlanStrengthensOnABusyPictureButCaps) {
  const int W = 32, H = 100;
  // A plain midtone already reads with one ink or the other; stripes of
  // black and light gray do not until the shade tames the gray.
  auto busy = stripes(W, H, 0xA0);
  WallShade s = planWallpaperShade(busy.data(), W, H, INKS);
  EXPECT_EQ(s.top, WallInk::Light);
  EXPECT_GT(s.topA, WALL_SHADE_DEFAULT.topA);
  EXPECT_GT(s.bottomA, WALL_SHADE_DEFAULT.bottomA);
  EXPECT_LT(s.topA, 0.6f);
  // Black and white: nothing up to the cap fixes it, so it stops there.
  auto harsh = stripes(W, H, 0xFF);
  s = planWallpaperShade(harsh.data(), W, H, INKS);
  EXPECT_FLOAT_EQ(s.topA, 0.6f);
  EXPECT_FLOAT_EQ(s.bottomA, 0.6f);
}

TEST(WallpaperShade, LightensUnderDarkInk) {
  const int W = 32, H = 100;
  uint16_t c = wallPack(0xA0, 0xA0, 0xA0);
  auto v = image(W, H, c);
  WallShade s = {WallInk::Dark, WallInk::Light, 0.4f, 0.3f};
  shadeWallpaper(v.data(), W, H, s);
  uint8_t r0, g0, b0, r, g, b;
  wallUnpack(c, r0, g0, b0);
  wallUnpack(v[0], r, g, b);
  EXPECT_GT(r, r0 + 30);
  for (int x = 0; x < W; x++) ASSERT_EQ(v[50 * W + x], c);
  wallUnpack(v[(H - 1) * W], r, g, b);
  EXPECT_LT(r, r0);
  // Never past full, every row.
  for (int y = 0; y < 45; y++) {
    wallUnpack(v[y * W + 1], r, g, b);
    EXPECT_GE(r, r0) << "row " << y;
  }
}

TEST(WallpaperThumb, AveragesBoxesOfTheFile) {
  uint32_t scratch[WALLPAPER_THUMB_SCRATCH];
  MemCard sd;
  const int W = 320, H = 240;
  // Left half red, right half blue; the top half's columns alternate black.
  std::vector<uint16_t> px((size_t)W * H);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint16_t c = x < W / 2 ? wallPack(0xF8, 0, 0) : wallPack(0, 0, 0xF8);
      px[y * W + x] = y < H / 2 && (x & 1) ? 0 : c;
    }
  sd.files[customWallpaperPath(false)] = std::vector<uint8_t>((uint8_t*)px.data(), (uint8_t*)(px.data() + px.size()));
  auto t = image(80, 60, 0xFFFF);
  ASSERT_TRUE(loadCustomThumbnail(&sd, t.data(), 80, 60, W, H, scratch));
  uint8_t r, g, b;
  wallUnpack(t[59 * 80 + 10], r, g, b);
  EXPECT_EQ(r, 0xFF);
  EXPECT_EQ(b, 0);
  wallUnpack(t[59 * 80 + 70], r, g, b);
  EXPECT_EQ(r, 0);
  EXPECT_EQ(b, 0xFF);
  wallUnpack(t[0 * 80 + 10], r, g, b);   // half the box is black
  EXPECT_NEAR(r, 0x80, 8);
  EXPECT_FALSE(sd.open[0].used);
}

TEST(WallpaperThumb, RejectsMissingAndBadSizes) {
  uint32_t scratch[WALLPAPER_THUMB_SCRATCH];
  MemCard sd;
  auto t = image(80, 60, 0);
  EXPECT_FALSE(loadCustomThumbnail(&sd, t.data(), 80, 60, 320, 240, scratch));
  sd.files[customWallpaperPath(false)] = std::vector<uint8_t>(1000, 1);
  EXPECT_FALSE(loadCustomThumbnail(&sd, t.data(), 80, 60, 320, 240, scratch));
  sd.files[customWallpaperPath(false)] = std::vector<uint8_t>(320 * 240 * 2, 1);
  EXPECT_FALSE(loadCustomThumbnail(&sd, t.data(), WALLPAPER_THUMB_MAX_SIDE + 1, 60, 320, 240, scratch));
  EXPECT_FALSE(loadCustomThumbnail(nullptr, t.data(), 80, 60, 320, 240, scratch));
  EXPECT_TRUE(loadCustomThumbnail(&sd, t.data(), 80, 60, 320, 240, scratch));
  // Portrait reads the other file.
  EXPECT_FALSE(loadCustomThumbnail(&sd, t.data(), 60, 80, 240, 320, scratch));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

namespace {

typedef WallpaperUpload::Result UpResult;

UpResult sendPicture(WallpaperUpload& up, char o, uint8_t fill, int chunk = 1436) {
  UpResult r = up.start(o, WallpaperUpload::PICTURE_BYTES);
  if (r != UpResult::Ok) return r;
  std::vector<uint8_t> buf((size_t)chunk, fill);
  for (int32_t left = WallpaperUpload::PICTURE_BYTES; left > 0; left -= chunk) {
    r = up.write(buf.data(), left < chunk ? (int)left : chunk);
    if (r != UpResult::Ok) return r;
  }
  return up.finish();
}

}  // namespace

TEST(WallpaperUpload, PairLandsOnlyWhenBothArrive) {
  MemCard sd;
  WallpaperUpload up;
  up.begin(&sd);
  EXPECT_EQ(sendPicture(up, 'l', 0x11), UpResult::Ok);
  EXPECT_EQ(up.percent(), 50);
  EXPECT_FALSE(sd.exists(customWallpaperPath(false)));
  EXPECT_TRUE(sd.exists(customWallpaperTmpPath(false)));
  EXPECT_EQ(sendPicture(up, 'p', 0x22), UpResult::Done);
  ASSERT_TRUE(sd.exists(customWallpaperPath(false)));
  ASSERT_TRUE(sd.exists(customWallpaperPath(true)));
  EXPECT_FALSE(sd.exists(customWallpaperTmpPath(false)));
  EXPECT_FALSE(sd.exists(customWallpaperTmpPath(true)));
  EXPECT_EQ(sd.files[customWallpaperPath(false)].size(), (size_t)WallpaperUpload::PICTURE_BYTES);
  EXPECT_EQ(sd.files[customWallpaperPath(true)][0], 0x22);
  std::vector<uint16_t> px(WALLPAPER_MAX_PIXELS);
  EXPECT_TRUE(loadCustomWallpaper(&sd, px.data(), 320, 240));
  EXPECT_TRUE(loadCustomWallpaper(&sd, px.data(), 240, 320));
}

TEST(WallpaperUpload, RejectsBadRequests) {
  MemCard sd;
  WallpaperUpload up;
  up.begin(&sd);
  EXPECT_EQ(up.start('x', WallpaperUpload::PICTURE_BYTES), UpResult::BadOrientation);
  EXPECT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES - 2), UpResult::BadSize);
  EXPECT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES + 2), UpResult::BadSize);
  EXPECT_FALSE(up.receiving());
  ASSERT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES), UpResult::Ok);
  EXPECT_EQ(up.start('p', WallpaperUpload::PICTURE_BYTES), UpResult::Busy);
  up.abort();
  sd.inserted = false;
  EXPECT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES), UpResult::NoCard);
  EXPECT_EQ(WallpaperUpload::httpStatus(UpResult::BadSize), 400);
  EXPECT_EQ(WallpaperUpload::httpStatus(UpResult::NoCard), 503);
  EXPECT_EQ(WallpaperUpload::httpStatus(UpResult::Done), 200);
}

TEST(WallpaperUpload, ShortOrLongBodyLeavesNothingBehind) {
  MemCard sd;
  WallpaperUpload up;
  up.begin(&sd);
  ASSERT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES), UpResult::Ok);
  uint8_t b[100] = {0};
  EXPECT_EQ(up.write(b, sizeof(b)), UpResult::Ok);
  EXPECT_EQ(up.finish(), UpResult::BadSize);
  EXPECT_FALSE(up.receiving());
  EXPECT_FALSE(sd.exists(customWallpaperTmpPath(false)));

  std::vector<uint8_t> big(WallpaperUpload::PICTURE_BYTES + 1, 0);
  ASSERT_EQ(up.start('l', WallpaperUpload::PICTURE_BYTES), UpResult::Ok);
  EXPECT_EQ(up.write(big.data(), (int)big.size()), UpResult::BadSize);
  EXPECT_FALSE(sd.exists(customWallpaperTmpPath(false)));
}

TEST(WallpaperUpload, OldPairSurvivesAHalfUpload) {
  MemCard sd;
  WallpaperUpload up;
  up.begin(&sd);
  ASSERT_EQ(sendPicture(up, 'l', 0x11), UpResult::Ok);
  ASSERT_EQ(sendPicture(up, 'p', 0x11), UpResult::Done);
  EXPECT_EQ(sendPicture(up, 'l', 0x33), UpResult::Ok);
  up.reset();
  EXPECT_FALSE(sd.exists(customWallpaperTmpPath(false)));
  EXPECT_EQ(sendPicture(up, 'p', 0x44), UpResult::Ok);
  EXPECT_EQ(sd.files[customWallpaperPath(false)][0], 0x11);
  EXPECT_EQ(sd.files[customWallpaperPath(true)][0], 0x11);
}
