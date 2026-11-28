#pragma once

#ifdef ESP32

#include <atomic>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/stream_buffer.h>
#include <mishmesh/core/WallpaperUpload.h>

namespace mishmesh {

struct SdCard;

// The wallpaper upload page on port 80 of whatever network WiFi has joined:
// GET / is the page, POST /upload?o=l|p takes one raw picture as the body.
// The server runs in the IDF's httpd task; bodies cross to the main loop
// through a small stream buffer, so only poll() touches the card and the
// loop never waits on the network. No auth: it runs only while the upload
// screen asks for it.
class Esp32WallpaperServer {
public:
  // The httpd task, its sockets and the transfer buffer are allocated here
  // and freed by stop(): the network exception to allocating only at begin.
  bool start(SdCard* sd);
  void stop();
  bool running() const { return _http != nullptr; }

  // From the main loop: writes what has arrived to the card and answers the
  // request. Returns true once, when a finished pair is in place.
  bool poll();

  const WallpaperUpload& upload() const { return _up; }
  // Bumps when a request ends; lastResult() says how.
  uint32_t seq() const { return _seq; }
  WallpaperUpload::Result lastResult() const { return _last; }

private:
  // What the httpd task asks of the main loop, one at a time. Each ask has
  // a generation: an answer counts only for its own, and an ask the httpd
  // task gave up waiting on is dropped. Plain loads and stores only: this
  // object lives in PSRAM, where compare-and-swap does not work.
  enum Ask : uint32_t { AskOpen, AskClose, AskAbort };
  static const size_t BUFFER_BYTES = 8192;
  // Per poll, so a frame is never held up long by the card.
  static const int POLL_BYTES = 4096;

  httpd_handle_t _http = nullptr;
  WallpaperUpload _up;
  StaticStreamBuffer_t _streamState;
  StreamBufferHandle_t _stream = nullptr;
  uint8_t* _streamBytes = nullptr;
  uint8_t* _chunk = nullptr;
  // Written by the httpd task.
  std::atomic<uint32_t> _askKind{AskOpen};
  std::atomic<uint32_t> _askGen{0};
  std::atomic<uint32_t> _droppedGen{0};
  // Written by the main loop.
  std::atomic<uint32_t> _answer{0};
  std::atomic<uint32_t> _answerGen{0};
  std::atomic<bool> _stopping{false};
  // Set by the httpd task before AskOpen.
  char _orient = 0;
  int32_t _bytes = 0;
  // Main loop only.
  uint32_t _doneGen = 0;
  uint32_t _openGen = 0;   // the ask that opened the picture now arriving
  WallpaperUpload::Result _body = WallpaperUpload::Result::Ok;
  uint32_t _seq = 0;
  WallpaperUpload::Result _last = WallpaperUpload::Result::Ok;

  void release();
  WallpaperUpload::Result ask(Ask a);
  void answer(uint32_t gen, WallpaperUpload::Result r, bool finished);
  static esp_err_t pageHandler(httpd_req_t* req);
  static esp_err_t uploadHandler(httpd_req_t* req);
};

}  // namespace mishmesh

#endif
