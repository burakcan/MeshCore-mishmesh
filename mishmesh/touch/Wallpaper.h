#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>
#include <mishmesh/core/WallpaperArt.h>

namespace mishmesh {

struct SdCard;

namespace touch {

// The picture behind Home and the lock screen (sharp) and behind the app
// drawer and quick settings (blurred, the theme's Surface tint baked in so a
// sheet frame is one opaque blit). Buffers are panel-sized, in PSRAM, made
// once in begin(). Both are redrawn in full, synchronously, only by set()
// and rebuild() (~250-320 ms): the shell calls those at boot under the
// boot logo and otherwise under a busy cover. Pixels change in place then.
class Wallpaper {
public:
  struct Timing {
    uint32_t drawMs;   // preset drawn or custom file read
    uint32_t blurMs;   // blur and tint
  };

  // false when PSRAM is short; everything then acts as None.
  bool begin(SdCard* sd);
  void set(WallpaperChoice c);
  WallpaperChoice choice() const { return _choice; }
  // What is drawn: Custom with no usable file for the orientation falls back
  // to the default preset.
  WallpaperChoice shown() const { return _shown; }
  // At the display's current size and in the current theme (the blurred
  // copy takes Surface and frostOpa()), after a rotation or a theme change.
  // The sharp picture carries the shade, which the blur must not see, so
  // both are redrawn either way.
  void rebuild();
  // From the main loop. True when a card went in while Custom is chosen, so
  // a picture that fell back can come back: the shell rebuilds then, or at
  // the next point it would anyway.
  bool cardReturned();

  bool has() const { return _shown != WallpaperChoice::None; }
  // The ink that reads over the sharp picture inside a (screen coordinates).
  WallInk inkAt(const lv_area_t& a) const;
  const lv_image_dsc_t* sharp() const { return &_sharp; }
  const lv_image_dsc_t* blurred() const { return &_blurred; }
  Timing timing() const { return _timing; }

  // A small unshaded picture of c, w x h (each at most
  // WALLPAPER_THUMB_MAX_SIDE, and w * h at most THUMB_PIXELS), in c's own
  // slot: a preset is generated, Custom is scaled down from this
  // orientation's file (mounting the card if one is in). A slot is kept until
  // asked for at another size or, for Custom, until the card or its files
  // change. nullptr for None, for Custom with no usable file, or when PSRAM
  // was short.
  static const int THUMB_PIXELS = 88 * 66;
  const lv_image_dsc_t* thumbnail(WallpaperChoice c, int w, int h);
  // Custom would have to be read from the card: thumbnail() will block.
  bool thumbnailSlow(WallpaperChoice c, int w, int h) const;
  // After new custom files were written.
  void customChanged() { _thumbKey[(int)WallpaperChoice::Custom - 1] = 0; }
  SdCard* card() const { return _sd; }

private:
  SdCard* _sd = nullptr;
  uint16_t* _px[2] = {nullptr, nullptr};
  uint16_t* _work = nullptr;
  uint16_t* _thumbs = nullptr;   // a THUMB_PIXELS slot per choice but None
  lv_image_dsc_t _thumb[WALLPAPER_CHOICES - 1] = {};
  // w << 16 | h of what a slot holds, 0 for nothing; a failed Custom read
  // is not kept, it is cheap to try again without a card.
  uint32_t _thumbKey[WALLPAPER_CHOICES - 1] = {};
  lv_image_dsc_t _sharp = {};
  lv_image_dsc_t _blurred = {};
  WallpaperChoice _choice = WallpaperChoice::None;
  WallpaperChoice _shown = WallpaperChoice::None;
  bool _hadCard = false;
  Timing _timing = {0, 0};

  void blur();
  static WallInks inks();
};

Wallpaper& wallpaper();

}  // namespace touch
}  // namespace mishmesh

#endif
