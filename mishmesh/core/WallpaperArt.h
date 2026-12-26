#pragma once

#include <stdint.h>

namespace mishmesh {

struct SdCard;

// Stored as its number (prefs "wall"): append only.
enum class WallpaperChoice : uint8_t { None, Aurora, Dusk, Mesh, Waves, Custom };
static const int WALLPAPER_CHOICES = 6;
static const WallpaperChoice WALLPAPER_DEFAULT = WallpaperChoice::Aurora;
// The longer side of the largest picture the code draws, loads or blurs.
static const int WALLPAPER_MAX_SIDE = 320;
// The panel's 320x240, either way round.
static const int WALLPAPER_MAX_PIXELS = 320 * 240;

const char* wallpaperName(WallpaperChoice c);
// A stored value from an older or newer build reads as the default.
WallpaperChoice wallpaperFromIndex(int i);

// Pixels are RGB565 in the panel's byte order: high byte first in memory, so
// on a little-endian MCU a pixel reads back as a byte-swapped uint16_t.
inline uint16_t wallPack(uint8_t r, uint8_t g, uint8_t b) {
  uint16_t v = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
  return (uint16_t)((v >> 8) | (v << 8));
}
// 8 bits per channel, the low bits refilled from the high ones.
void wallUnpack(uint16_t px, uint8_t& r, uint8_t& g, uint8_t& b);

// Draws a generated preset into w x h pixels (both sides at most
// WALLPAPER_MAX_SIDE). False, and the pixels untouched, for None and Custom.
bool drawWallpaperPreset(WallpaperChoice c, uint16_t* px, int w, int h);

// Box blur of src into dst (`passes` each way, which approaches a Gaussian),
// edges clamped, then `tint` (0xRRGGBB) mixed over at tintAlpha / 255 and
// dithered back to 565. src and dst must be different buffers; work holds
// WALLPAPER_BLUR_WORK uint16_t.
static const int WALLPAPER_BLUR_WORK = 3 * WALLPAPER_MAX_PIXELS;
void blurWallpaper(const uint16_t* src, uint16_t* dst, uint16_t* work, int w, int h, int radius, int passes,
                   uint32_t tint, uint8_t tintAlpha);

// Which ink reads better over part of a picture: Light (as on the dark
// scheme) or Dark. Colors are 0xRRGGBB.
enum class WallInk : uint8_t { Light, Dark };
struct WallInks {
  uint32_t light, dark;
};
// Over x0..x1 by y0..y1 (ends exclusive, clipped to the picture), by WCAG
// contrast against the brightest tenth of the pixels for light ink and the
// darkest tenth for dark, so a few bright clouds behind white text count
// against it.
WallInk wallpaperInk(const uint16_t* px, int w, int h, int x0, int y0, int x1, int y1, WallInks inks);

// The shade at the top and bottom edges (the mockup's: strongest at the
// edge, none through the middle) so the status bar, clock and dock read on
// any image. Toward black under light ink, toward white under dark; a is
// how far at the edge, 0..1.
struct WallShade {
  WallInk top, bottom;
  float topA, bottomA;
};
static const WallShade WALL_SHADE_DEFAULT = {WallInk::Light, WallInk::Light, 0.28f, 0.30f};
// Picks each edge's ink from the unshaded picture, then the least shade from
// the default up that gets that ink to 4.5:1 where the text sits, capped so
// a busy photo still shows through.
WallShade planWallpaperShade(const uint16_t* px, int w, int h, WallInks inks);
// Goes on after the blurred copy is made: a sheet's glass has its own tint.
void shadeWallpaper(uint16_t* px, int w, int h, const WallShade& s = WALL_SHADE_DEFAULT);

// Thumbnails for a picker: at most this on either side.
static const int WALLPAPER_THUMB_MAX_SIDE = 96;

// The uploaded picture, one file per orientation, raw pixels as above with
// no header. An upload writes the .tmp name and renames it over the .bin.
const char* customWallpaperPath(bool portrait);
const char* customWallpaperTmpPath(bool portrait);
bool customWallpaperSizeOk(int32_t bytes, int w, int h);
// Whether a load for w x h would find a file of the right size.
bool hasCustomWallpaper(SdCard* sd, int w, int h);
// Reads the file for w x h (portrait when h > w) into px, mounting the card
// if needed. False when there is no card, no file, or its size is wrong; px
// may then hold part of a read.
bool loadCustomWallpaper(SdCard* sd, uint16_t* px, int w, int h);
// The same file for w x h, box-averaged down to tw x th into px (both at
// most WALLPAPER_THUMB_MAX_SIDE and no larger than w x h). Streams a row at
// a time through scratch (WALLPAPER_THUMB_SCRATCH words), so it needs no
// full-size buffer. False as loadCustomWallpaper.
static const int WALLPAPER_THUMB_SCRATCH = WALLPAPER_MAX_SIDE / 2 + WALLPAPER_THUMB_MAX_SIDE * 3;
bool loadCustomThumbnail(SdCard* sd, uint16_t* px, int tw, int th, int w, int h, uint32_t* scratch);

}  // namespace mishmesh
