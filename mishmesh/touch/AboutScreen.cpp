#ifdef MISHMESH_TOUCH_UI

#include "AboutScreen.h"
#include "Ui.h"
#include "Wordmark.h"
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const char SUPPORT_URL[] = "https://ko-fi.com/burak_can";
static const int SIDE_MIN_W = 150;
static const int QR_SIZE = 112;

lv_obj_t* AboutScreen::build(AppServices* app, Nav* nav) {
  lv_obj_t* scr = open(nav, "About");
  lv_obj_t* body = settingsList(scr);
  lv_obj_set_style_pad_top(body, theme::space(3), 0);

  lv_obj_t* top = box(body);
  lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(top, theme::space(6), 0);
  // Scanners want dark modules on light, whatever the scheme.
  lv_obj_t* qr = lv_qrcode_create(top);
  lv_qrcode_set_size(qr, QR_SIZE);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_qrcode_set_quiet_zone(qr, true);
  lv_qrcode_update(qr, SUPPORT_URL, (uint32_t)strlen(SUPPORT_URL));

  lv_obj_t* text = box(top);
  lv_obj_set_height(text, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(text, 1);
  lv_obj_set_style_min_width(text, SIDE_MIN_W, 0);   // in portrait it wraps below the code
  lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(text, theme::space(1), 0);
  lv_image_set_src(lv_image_create(text), &WORDMARK);
  lv_obj_t* ask = label(text, Type::Small, Token::TextDim, "Support development\nko-fi.com/burak_can");
  lv_obj_set_width(ask, LV_PCT(100));
  lv_label_set_long_mode(ask, LV_LABEL_LONG_MODE_WRAP);

  groupGap(body);
  SystemStats s;
  if (app != nullptr && app->systemStats(s)) {
    if (s.mishmeshVersion != nullptr) infoRow(body, "mishmesh", s.mishmeshVersion);
    if (s.meshcoreVersion != nullptr) infoRow(body, "MeshCore", s.meshcoreVersion);
  }
  infoRow(body, "Built with", "LVGL (MIT), Inter (OFL), Lucide (ISC)");
  infoRow(body, "Emoji", "Twemoji by Twitter, CC BY 4.0");
  return scr;
}

}  // namespace touch
}  // namespace mishmesh

#endif
