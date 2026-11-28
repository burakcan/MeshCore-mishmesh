#pragma once

#include <stdint.h>
#include <mishmesh/core/WallpaperArt.h>

namespace mishmesh {

struct SdCard;

// The card side of a browser upload: the two raw pictures (landscape and
// portrait, see customWallpaperPath) arrive one request each and are written
// to their .tmp names. Only once both are in are they renamed over the .bin
// files, so a half-finished upload leaves the old pair alone (a failure
// between the two renames can still leave them mismatched).
// Main loop only; the transport hands it the bodies a chunk at a time.
class WallpaperUpload {
public:
  enum class Result : uint8_t {
    Ok,               // this picture is stored; the other one is still to come
    Done,             // both stored and in place
    Busy,             // a picture is already arriving
    NoCard,
    BadOrientation,
    BadSize,
    WriteFailed,
    Interrupted,      // the connection went before the body was in
  };
  // Either orientation: the panel's 320x240.
  static const int32_t PICTURE_BYTES = WALLPAPER_MAX_PIXELS * 2;

  void begin(SdCard* sd);
  // Forgets a picture stored without its partner, deleting both .tmp files.
  void reset();
  // orient is 'l' or 'p'; bytes is the body length the request declares.
  Result start(char orient, int32_t bytes);
  Result write(const void* data, int n);
  Result finish();
  // Drops the picture arriving now, its .tmp file too.
  void abort();

  bool receiving() const { return _file >= 0; }
  // Of the whole pair, 0..100.
  int percent() const;

  static int httpStatus(Result r);
  static const char* message(Result r);

private:
  SdCard* _sd = nullptr;
  int _file = -1;
  bool _portrait = false;
  int32_t _written = 0;
  bool _stored[2] = {false, false};

  Result fail(Result r);
};

}  // namespace mishmesh
