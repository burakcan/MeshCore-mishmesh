#ifdef MISHMESH_TOUCH_UI

#include "PathScreen.h"
#include "Ui.h"
#include <stdio.h>
#include <mishmesh/core/MsgTypes.h>
#include <mishmesh/core/ThreadLogic.h>

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const int HOP_LABEL = 34;

static void note(lv_obj_t* scr, const char* text) {
  lv_obj_t* l = label(scr, Type::Body, Token::TextDim, text);
  lv_obj_add_flag(l, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_center(l);
}

// A row: a dim lead ("1", "#2  3h | 5.5dB") over or beside the hop's name.
static void addRow(lv_obj_t* list, const char* lead, const char* name) {
  lv_obj_t* r = box(list);
  lv_obj_add_style(r, theme::style(theme::Style::ListRow), 0);
  lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  label(r, Type::Small, Token::TextDim, lead);
  lv_obj_t* n = label(r, Type::Body, Token::Text, name);
  lv_obj_set_flex_grow(n, 1);
  lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_DOTS);
}

lv_obj_t* PathScreen::build(MessagesService* svc, Nav* nav, const ConvoKey& key, int idx) {
  _nav = nav;
  MessageView m;
  bool ok = svc != nullptr && svc->getMessage(key, idx, m);
  char title[24] = "Path";
  if (ok) pathTitle(m, title, sizeof(title));

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, title, backClicked, this);
  lv_obj_t* list = box(scr);
  lv_obj_set_width(list, LV_PCT(100));
  lv_obj_set_flex_grow(list, 1);
  lv_obj_set_style_pad_hor(list, theme::SIDE_PAD, 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(list, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  if (!ok) return scr;

  char lead[32], name[HOP_LABEL];
  if (m.kind == KIND_OUT_CHAN) {
    int rc = svc->repeatCount(key, idx);
    if (rc == 0) {
      note(scr, m.heardCount ? "Details not available" : "Not heard yet");
      return scr;
    }
    for (int r = 0; r < rc; r++) {
      RepeatView rv;
      if (!svc->getRepeat(key, idx, r, rv)) continue;
      snprintf(lead, sizeof(lead), "#%d  %uh | %.1fdB", r + 1, (unsigned)rv.hops, (double)rv.snrx4 / 4.0);
      // path[0] is our nearest repeater; the one we heard this echo from is
      // the last hop.
      if (rv.hops > 0) {
        uint8_t size = pathHashSize(rv.pathLen);
        hopLabel(*svc, rv.path + (rv.hops - 1) * size, size, name, sizeof(name));
      } else {
        snprintf(name, sizeof(name), "(direct)");
      }
      addRow(list, lead, name);
    }
    return scr;
  }
  if (m.hops == 0 || m.path == nullptr) {
    note(scr, "Direct (no path)");
    return scr;
  }
  uint8_t size = pathHashSize(m.pathLen);
  for (int h = 0; h < m.hops; h++) {
    snprintf(lead, sizeof(lead), "%d", h + 1);
    hopLabel(*svc, m.path + h * size, size, name, sizeof(name));
    addRow(list, lead, name);
  }
  return scr;
}

void PathScreen::backClicked(lv_event_t* e) { ((PathScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
