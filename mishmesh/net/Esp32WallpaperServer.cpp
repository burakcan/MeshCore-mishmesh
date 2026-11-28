#ifdef ESP32

#include "Esp32WallpaperServer.h"
#include "WallpaperPage.h"
#include <esp_heap_caps.h>
#include <string.h>

namespace mishmesh {

typedef WallpaperUpload::Result Result;

// The longest the httpd task waits on the main loop, which may be busy
// redrawing the wallpaper under a cover for a few hundred ms.
static const uint32_t ANSWER_WAIT_MS = 10000;
// In seconds; with the send timeout it bounds how long stop() can wait on a
// stalled client.
static const int RECV_TIMEOUT_S = 2;
static const int RECV_RETRIES = 3;

bool Esp32WallpaperServer::start(SdCard* sd) {
  if (running()) return true;
  _up.begin(sd);
  _askGen = _droppedGen = _answerGen = 0;
  _doneGen = _openGen = 0;
  _stopping = false;
  // The transfer buffers go in PSRAM: internal RAM is tight with WiFi, BLE
  // and LVGL all up.
  _streamBytes = (uint8_t*)heap_caps_malloc(BUFFER_BYTES + 1, MALLOC_CAP_SPIRAM);
  _chunk = (uint8_t*)heap_caps_malloc(POLL_BYTES, MALLOC_CAP_SPIRAM);
  if (_streamBytes != nullptr)
    _stream = xStreamBufferCreateStatic(BUFFER_BYTES, 1, _streamBytes, &_streamState);
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  // The upload handler keeps a 1 KB receive buffer on this stack.
  c.stack_size = 6144;
  c.core_id = 0;
  c.max_open_sockets = 3;
  c.max_uri_handlers = 2;
  c.lru_purge_enable = true;
  c.recv_wait_timeout = RECV_TIMEOUT_S;
  c.send_wait_timeout = RECV_TIMEOUT_S;
  if (_stream == nullptr || _chunk == nullptr || httpd_start(&_http, &c) != ESP_OK) {
    _http = nullptr;
    release();
    return false;
  }
  httpd_uri_t page = {};
  page.uri = "/";
  page.method = HTTP_GET;
  page.handler = pageHandler;
  page.user_ctx = this;
  httpd_uri_t upload = {};
  upload.uri = "/upload";
  upload.method = HTTP_POST;
  upload.handler = uploadHandler;
  upload.user_ctx = this;
  httpd_register_uri_handler(_http, &page);
  httpd_register_uri_handler(_http, &upload);
  return true;
}

void Esp32WallpaperServer::stop() {
  if (!running()) return;
  // A handler waiting on the main loop or the stream gives up on this, so
  // httpd_stop() is not left waiting for it.
  _stopping = true;
  httpd_stop(_http);
  _http = nullptr;
  _up.reset();
  release();
  _stopping = false;
}

void Esp32WallpaperServer::release() {
  if (_stream != nullptr) vStreamBufferDelete(_stream);
  _stream = nullptr;
  heap_caps_free(_streamBytes);
  heap_caps_free(_chunk);
  _streamBytes = _chunk = nullptr;
}

bool Esp32WallpaperServer::poll() {
  if (!running()) return false;
  // An open the httpd task stopped waiting for has nobody sending its body.
  if (_up.receiving() && _droppedGen.load() >= _openGen) _up.abort();
  uint32_t gen = _askGen.load();
  bool asked = gen != _doneGen && gen > _droppedGen.load();
  if (gen != _doneGen && !asked) _doneGen = gen;
  Ask a = (Ask)_askKind.load();
  // A newer ask may have replaced the kind just read; take it next time.
  if (_askGen.load() != gen) return false;
  if (asked && a == AskOpen) {
    _body = Result::Ok;
    _openGen = gen;
    Result r = _up.start(_orient, _bytes);
    answer(gen, r, r != Result::Ok);
    return false;
  }
  if (asked && a == AskAbort) {
    _up.abort();
    xStreamBufferReset(_stream);
    answer(gen, Result::Interrupted, true);
    return false;
  }
  // After a failed write the rest of the body is still read and dropped, so
  // the client gets to see the answer.
  for (int moved = 0; moved < POLL_BYTES;) {
    size_t n = xStreamBufferReceive(_stream, _chunk, POLL_BYTES - moved, 0);
    if (n == 0) break;
    moved += (int)n;
    if (_body != Result::Ok || !_up.receiving()) continue;
    Result r = _up.write(_chunk, (int)n);
    if (r != Result::Ok) _body = r;
  }
  if (!asked || a != AskClose || !xStreamBufferIsEmpty(_stream)) return false;
  Result r = _body != Result::Ok ? _body : _up.finish();
  answer(gen, r, true);
  return r == Result::Done;
}

void Esp32WallpaperServer::answer(uint32_t gen, Result r, bool finished) {
  _last = r;
  if (finished) _seq++;
  _doneGen = gen;
  _answer = (uint32_t)r;
  _answerGen = gen;
}

// httpd task. A drop is final: a late answer to it is ignored here, and
// poll() aborts an open it made.
Result Esp32WallpaperServer::ask(Ask a) {
  uint32_t gen = _askGen.load() + 1;
  _askKind = a;
  _askGen = gen;
  for (uint32_t waited = 0; _answerGen.load() != gen; waited += 5) {
    if (_stopping || waited >= ANSWER_WAIT_MS) {
      _droppedGen = gen;
      return Result::Interrupted;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  return (Result)_answer.load();
}

static esp_err_t reply(httpd_req_t* req, int status, const char* text) {
  const char* line = status == 200   ? "200 OK"
                     : status == 400 ? "400 Bad Request"
                     : status == 409 ? "409 Conflict"
                     : status == 411 ? "411 Length Required"
                     : status == 413 ? "413 Payload Too Large"
                     : status == 415 ? "415 Unsupported Media Type"
                     : status == 503 ? "503 Service Unavailable"
                                     : "500 Internal Server Error";
  httpd_resp_set_status(req, line);
  httpd_resp_set_type(req, "text/plain");
  return httpd_resp_sendstr(req, text);
}

static esp_err_t replyResult(httpd_req_t* req, Result r) {
  return reply(req, WallpaperUpload::httpStatus(r), WallpaperUpload::message(r));
}

esp_err_t Esp32WallpaperServer::pageHandler(httpd_req_t* req) {
  httpd_resp_set_type(req, "text/html");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, WALLPAPER_PAGE, WALLPAPER_PAGE_LEN);
}

// Wrong types and sizes are turned away before any of the body is read;
// httpd then drains it so the client gets to read the answer.
esp_err_t Esp32WallpaperServer::uploadHandler(httpd_req_t* req) {
  Esp32WallpaperServer* self = (Esp32WallpaperServer*)req->user_ctx;
  char query[16] = "", o[4] = "", type[32] = "";
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK)
    httpd_query_key_value(query, "o", o, sizeof(o));
  // A page from elsewhere on the LAN can only send a cross-origin POST
  // without a preflight as text/plain or a form; this type needs one, and
  // nothing here answers it.
  httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type));
  if (strcmp(type, "application/octet-stream") != 0)
    return reply(req, 415, "Send the picture as application/octet-stream");
  if (req->content_len == 0) return reply(req, 411, "Send the picture with a Content-Length");
  if (req->content_len > (size_t)WallpaperUpload::PICTURE_BYTES)
    return reply(req, 413, WallpaperUpload::message(Result::BadSize));
  self->_orient = o[1] == '\0' ? o[0] : '?';
  self->_bytes = (int32_t)req->content_len;
  Result r = self->ask(AskOpen);
  if (r != Result::Ok) return replyResult(req, r);

  uint8_t buf[1024];
  int timeouts = 0;
  for (size_t left = req->content_len; left > 0;) {
    int n = httpd_req_recv(req, (char*)buf, left < sizeof(buf) ? left : sizeof(buf));
    if (n == HTTPD_SOCK_ERR_TIMEOUT && !self->_stopping && ++timeouts < RECV_RETRIES) continue;
    if (n <= 0 || self->_stopping) {
      self->ask(AskAbort);
      return ESP_FAIL;
    }
    timeouts = 0;
    for (int sent = 0; sent < n;) {
      if (self->_stopping) {
        self->ask(AskAbort);
        return ESP_FAIL;
      }
      sent += (int)xStreamBufferSend(self->_stream, buf + sent, n - sent, pdMS_TO_TICKS(100));
    }
    left -= n;
  }
  return replyResult(req, self->ask(AskClose));
}

}  // namespace mishmesh

#endif
