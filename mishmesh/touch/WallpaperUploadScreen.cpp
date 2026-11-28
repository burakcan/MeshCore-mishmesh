#ifdef MISHMESH_TOUCH_UI

#include "WallpaperUploadScreen.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <stdio.h>
#include <mishmesh/core/SdCard.h>
#include <mishmesh/core/Wifi.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int QR_SIZE = 140;
// The body moves to the card a few KB a tick, so the tick is short.
static const uint32_t TICK_MS = 20;

lv_obj_t* WallpaperUploadScreen::build(AppServices* app, Nav* nav) {
  _wifi = app != nullptr ? app->wifi() : nullptr;
  _sd = app != nullptr ? app->sdCard() : nullptr;
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Upload wallpaper", backClicked, this);
  _body = box(scr);
  lv_obj_set_width(_body, LV_PCT(100));
  lv_obj_set_flex_grow(_body, 1);
  lv_obj_set_style_pad_hor(_body, theme::SIDE_PAD, 0);
  _screen = scr;
  _mode = Mode::None;
  _failed = false;
  _paused = false;
  _seenSeq = _server.seq();
  lv_obj_add_event_cb(scr, resized, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, TICK_MS, this);
  fill(wanted());
  return scr;
}

WallpaperUploadScreen::Mode WallpaperUploadScreen::wanted() {
  SdState card = _sd != nullptr ? _sd->state() : SdState::NoCard;
  if (card == SdState::NoCard) return Mode::NoCard;
  if (card == SdState::Unreadable) return Mode::BadCard;
  if (_wifi == nullptr || !_wifi->enabled()) return Mode::WifiOff;
  if (!_wifi->online()) return Mode::Joining;
  if (_failed) return Mode::Failed;
  return Mode::Serving;
}

void WallpaperUploadScreen::fill(Mode m) {
  _mode = m;
  _status = nullptr;
  lv_obj_clean(_body);
  switch (m) {
    case Mode::NoCard: message("Insert an SD card", "The picture is stored on the card.", false); break;
    case Mode::BadCard: message("Can't read the SD card", "Try taking it out and putting it back.", false); break;
    case Mode::WifiOff: message("Wi-Fi is off", "The upload page is served over Wi-Fi.", true); break;
    case Mode::Joining: message("Not connected", "Join a Wi-Fi network to upload from a browser.", true); break;
    case Mode::Failed: message("Couldn't start the upload page", "Go back and try again.", false); break;
    case Mode::Serving: fillServing(); break;
    default: break;
  }
  flow();
}

void WallpaperUploadScreen::message(const char* title, const char* body, bool wifiButton) {
  lv_obj_t* col = box(_body);
  lv_obj_set_size(col, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(col, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(col, theme::space(2), 0);
  lv_obj_center(col);
  label(col, Type::BodyStrong, Token::Text, title);
  lv_obj_t* l = label(col, Type::Small, Token::TextDim, body);
  lv_obj_set_width(l, LV_PCT(100));
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  if (!wifiButton) return;
  lv_obj_t* b = actionButton(col, theme::Icon::Wifi, "Wi-Fi settings", true, wifiClicked, this);
  lv_obj_set_width(b, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(b, theme::space(5), 0);
  lv_obj_set_style_margin_top(b, theme::space(2), 0);
}

void WallpaperUploadScreen::fillServing() {
  char ip[16], url[32];
  _wifi->address(ip, sizeof(ip));
  int len = snprintf(url, sizeof(url), "http://%s/", ip);
  // Scanners want dark modules on light, whatever the scheme.
  lv_obj_t* qr = lv_qrcode_create(_body);
  lv_qrcode_set_size(qr, QR_SIZE);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_qrcode_set_quiet_zone(qr, true);
  lv_qrcode_update(qr, url, (uint32_t)len);
  lv_obj_t* text = box(_body);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(text, theme::space(1), 0);
  lv_obj_set_width(label(text, Type::BodyStrong, Token::Text, url), LV_PCT(100));
  lv_obj_t* hint = label(text, Type::Small, Token::TextDim, "Open on a phone or computer on the same Wi-Fi.");
  lv_obj_set_width(hint, LV_PCT(100));
  _status = label(text, Type::Small, Token::Text, "");
  lv_obj_set_width(_status, LV_PCT(100));
  lv_obj_set_style_margin_top(_status, theme::space(1), 0);
}

// Side by side in landscape, stacked in portrait.
void WallpaperUploadScreen::flow() {
  bool tall = portrait();
  lv_obj_set_flex_flow(_body, tall ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(_body, tall ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                        LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_gap(_body, theme::space(3), 0);
  if (_mode != Mode::Serving) return;
  lv_obj_t* text = lv_obj_get_child(_body, 1);
  lv_obj_set_width(text, tall ? LV_PCT(100) : 0);
  lv_obj_set_flex_grow(text, tall ? 0 : 1);
  lv_obj_t* const parts[] = {lv_obj_get_child(text, 0), lv_obj_get_child(text, 1), _status};
  for (lv_obj_t* p : parts) lv_obj_set_style_text_align(p, tall ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT, 0);
}

void WallpaperUploadScreen::showStatus() {
  if (_status == nullptr) return;
  const WallpaperUpload& up = _server.upload();
  if (up.receiving()) {
    char line[24];
    snprintf(line, sizeof(line), "Receiving... %d%%", up.percent());
    setColor(_status, Token::Text);
    setText(_status, line);
    return;
  }
  if (_server.seq() == _seenSeq) return;
  _seenSeq = _server.seq();
  WallpaperUpload::Result r = _server.lastResult();
  bool bad = WallpaperUpload::httpStatus(r) != 200;
  setColor(_status, bad ? Token::Danger : Token::Text);
  setText(_status, r == WallpaperUpload::Result::Ok ? "Receiving..." : WallpaperUpload::message(r));
}

void WallpaperUploadScreen::tick(lv_timer_t* t) {
  WallpaperUploadScreen* self = (WallpaperUploadScreen*)lv_timer_get_user_data(t);
  Mode m = self->wanted();
  if (m == Mode::Serving && self->_paused) return;
  if (m == Mode::Serving && !self->_server.running() && !self->_server.start(self->_sd)) {
    self->_failed = true;
    m = Mode::Failed;
  }
  if (m != Mode::Serving) self->_server.stop();
  if (m != self->_mode) self->fill(m);
  if (m != Mode::Serving) return;
  if (self->_server.poll()) {
    wallpaper().customChanged();
    self->_nav->setWallpaper(WallpaperChoice::Custom);
  }
  self->showStatus();
}

void WallpaperUploadScreen::wifiClicked(lv_event_t* e) {
  ((WallpaperUploadScreen*)lv_event_get_user_data(e))->_nav->openWifi();
}

void WallpaperUploadScreen::resized(lv_event_t* e) {
  WallpaperUploadScreen* self = (WallpaperUploadScreen*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == lv_event_get_current_target(e) && turned(e)) self->flow();
}

void WallpaperUploadScreen::deleted(lv_event_t* e) {
  WallpaperUploadScreen* self = (WallpaperUploadScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  self->_server.stop();
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void WallpaperUploadScreen::backClicked(lv_event_t* e) {
  ((WallpaperUploadScreen*)lv_event_get_user_data(e))->_nav->back();
}

}  // namespace touch
}  // namespace mishmesh

#endif
