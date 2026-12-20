#pragma once

#include <mishmesh/core/WallpaperUpload.h>

namespace mishmesh {

struct SdCard;

// The page has no network of its own, so the upload screen never gets to serve.
class Esp32WallpaperServer {
public:
  bool start(SdCard*) { return false; }
  void stop() {}
  bool running() const { return false; }
  bool poll() { return false; }
  const WallpaperUpload& upload() const { return _up; }
  uint32_t seq() const { return 0; }
  WallpaperUpload::Result lastResult() const { return WallpaperUpload::Result::Ok; }
private:
  WallpaperUpload _up;
};

}  // namespace mishmesh
