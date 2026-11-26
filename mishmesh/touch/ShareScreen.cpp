#ifdef MISHMESH_TOUCH_UI

#include "ShareScreen.h"
#include "Ui.h"
#include <string.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/ChatSettings.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int QR_SIZE = 150;

lv_obj_t* ShareScreen::build(MessagesService* svc, Nav* nav, const ConvoKey& key) {
  _nav = nav;
  ChatRow row;
  bool found = svc != nullptr && findChat(*svc, key, row);
  char keyHex[33] = "";
  bool hasKey = svc != nullptr && svc->channelKeyHex(key, keyHex, sizeof(keyHex));

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(scr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  header(scr, found ? row.name : "Share", backClicked, this);
  if (!hasKey) {
    lv_obj_t* l = label(scr, Type::Body, Token::TextDim, "No key for this channel");
    lv_obj_add_flag(l, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_center(l);
    return scr;
  }

  static char uri[200];
  int len = channelShareUri(found ? row.name : "", keyHex, uri, sizeof(uri));
  // Scanners want dark modules on light, whatever the scheme.
  lv_obj_t* qr = lv_qrcode_create(scr);
  lv_qrcode_set_size(qr, QR_SIZE);
  lv_qrcode_set_dark_color(qr, lv_color_black());
  lv_qrcode_set_light_color(qr, lv_color_white());
  lv_qrcode_set_quiet_zone(qr, true);
  lv_qrcode_update(qr, uri, (uint32_t)len);
  lv_obj_set_style_margin_top(qr, theme::space(1), 0);

  lv_obj_t* k = label(scr, Type::Caption, Token::TextDim, keyHex);
  lv_obj_set_style_margin_top(k, theme::space(2), 0);
  return scr;
}

void ShareScreen::backClicked(lv_event_t* e) { ((ShareScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
