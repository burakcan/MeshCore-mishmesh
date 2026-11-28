#include "WallpaperUpload.h"
#include "SdCard.h"

namespace mishmesh {

static_assert(WallpaperUpload::PICTURE_BYTES == 153600, "the page and the error messages say 153600 bytes");

void WallpaperUpload::begin(SdCard* sd) {
  _sd = sd;
  reset();
}

void WallpaperUpload::reset() {
  abort();
  _stored[0] = _stored[1] = false;
  if (_sd == nullptr) return;
  _sd->remove(customWallpaperTmpPath(false));
  _sd->remove(customWallpaperTmpPath(true));
}

WallpaperUpload::Result WallpaperUpload::start(char orient, int32_t bytes) {
  if (receiving()) return Result::Busy;
  if (orient != 'l' && orient != 'p') return Result::BadOrientation;
  bool portrait = orient == 'p';
  if (!customWallpaperSizeOk(bytes, portrait ? 240 : 320, portrait ? 320 : 240)) return Result::BadSize;
  if (_sd == nullptr || !_sd->mount()) return Result::NoCard;
  _file = _sd->openWrite(customWallpaperTmpPath(portrait));
  if (_file < 0) return Result::WriteFailed;
  _portrait = portrait;
  _written = 0;
  _stored[portrait] = false;
  return Result::Ok;
}

WallpaperUpload::Result WallpaperUpload::write(const void* data, int n) {
  if (!receiving()) return Result::WriteFailed;
  if (n < 0 || n > PICTURE_BYTES - _written) return fail(Result::BadSize);
  if (n > 0 && _sd->write(_file, data, n) != n) return fail(Result::WriteFailed);
  _written += n;
  return Result::Ok;
}

WallpaperUpload::Result WallpaperUpload::finish() {
  if (!receiving()) return Result::WriteFailed;
  if (_written != PICTURE_BYTES) return fail(Result::BadSize);
  _sd->close(_file);
  _file = -1;
  _stored[_portrait] = true;
  if (!_stored[0] || !_stored[1]) return Result::Ok;
  _stored[0] = _stored[1] = false;
  bool ok = _sd->rename(customWallpaperTmpPath(false), customWallpaperPath(false));
  ok = _sd->rename(customWallpaperTmpPath(true), customWallpaperPath(true)) && ok;
  return ok ? Result::Done : Result::WriteFailed;
}

void WallpaperUpload::abort() {
  if (!receiving()) return;
  _sd->close(_file);
  _file = -1;
  _sd->remove(customWallpaperTmpPath(_portrait));
}

WallpaperUpload::Result WallpaperUpload::fail(Result r) {
  abort();
  return r;
}

int WallpaperUpload::percent() const {
  int32_t have = 0;
  for (int o = 0; o < 2; o++)
    if (_stored[o] && !(receiving() && o == (int)_portrait)) have += PICTURE_BYTES;
  if (receiving()) have += _written;
  return (int)(have * 100 / (2 * PICTURE_BYTES));
}

int WallpaperUpload::httpStatus(Result r) {
  switch (r) {
    case Result::Ok:
    case Result::Done: return 200;
    case Result::Busy: return 409;
    case Result::NoCard: return 503;
    case Result::BadOrientation:
    case Result::BadSize:
    case Result::Interrupted: return 400;
    default: return 500;
  }
}

const char* WallpaperUpload::message(Result r) {
  switch (r) {
    case Result::Ok: return "Stored";
    case Result::Done: return "Wallpaper set";
    case Result::Busy: return "Another upload is running";
    case Result::NoCard: return "No SD card in the device";
    case Result::BadOrientation: return "Unknown orientation: use o=l or o=p";
    case Result::BadSize: return "Wrong size: a picture is 153600 bytes";
    case Result::Interrupted: return "The upload was cut off";
    default: return "Could not write to the SD card";
  }
}

}  // namespace mishmesh
