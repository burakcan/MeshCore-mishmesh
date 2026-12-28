#ifdef MISHMESH_TOUCH_UI

#include "SetupScreen.h"
#include "Ui.h"
#include "Wordmark.h"
#include <stdio.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/core/NameValidation.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/WorldClock.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

void SetupScreen::begin(AppServices* app) {
  _app = app;
  _step = Welcome;
  if (app != nullptr) _draft.load(*app);
}

lv_obj_t* SetupScreen::build(Nav* nav) {
  open(nav, "");
  _body = box(_screen);
  lv_obj_set_width(_body, LV_PCT(100));
  lv_obj_set_flex_grow(_body, 1);
  lv_obj_set_flex_flow(_body, LV_FLEX_FLOW_COLUMN);
  show();
  return _screen;
}

void SetupScreen::previous() {
  if (_step == Welcome) return;
  _step--;
  show();
}

void SetupScreen::message(Icon icon, const char* title, const char* text) {
  lv_obj_t* b = box(_body);
  lv_obj_set_width(b, LV_PCT(100));
  lv_obj_set_flex_grow(b, 1);
  lv_obj_set_style_pad_hor(b, theme::space(6), 0);
  lv_obj_set_style_pad_row(b, theme::space(2), 0);
  lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  if (_step == Welcome) lv_image_set_src(lv_image_create(b), &WORDMARK);
  else iconLabel(b, icon, 24, Token::Accent);
  label(b, Type::Title, Token::Text, title);
  lv_obj_t* l = label(b, Type::Body, Token::TextDim, text);
  lv_obj_set_width(l, LV_PCT(100));
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}

void SetupScreen::show() {
  static const char* const TITLES[STEP_COUNT] = {"", "Name", "Radio region", "Time", ""};
  bool framed = _step != Welcome && _step != Done;
  setText(lv_obj_get_child(_header, 1), TITLES[_step]);
  if (framed) lv_obj_remove_flag(_header, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_header, LV_OBJ_FLAG_HIDDEN);

  lv_obj_clean(_body);
  const char* next = "Next";
  lv_obj_t* current = nullptr;
  switch (_step) {
    case Welcome:
      message(Icon::Waypoints, "Welcome", "A few questions and this node is ready for the mesh.");
      next = "Start";
      break;
    case Name: {
      lv_obj_t* list = settingsList(_body);
      setText(rowValue(row(list, "Name", EditName, true)), _draft.name);
      lv_obj_t* hint = label(list, Type::Small, Token::TextDim, "Others see it when you send them a message.");
      lv_obj_set_width(hint, LV_PCT(100));
      lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
      break;
    }
    case Region: {
      lv_obj_t* list = settingsList(_body);
      for (int i = 0; i < PRESET_COUNT; i++) {
        lv_obj_t* r = row(list, PRESETS[i].name, i);
        if (i != _draft.preset) continue;
        iconLabel(r, Icon::Check, 18, Token::Accent);
        current = r;
      }
      break;
    }
    case Time: {
      lv_obj_t* list = settingsList(_body);
      bool set = _draft.tzCity >= 0 && _draft.tzCity < worldCityCount();
      setText(rowValue(row(list, "Time zone", Zone, true)), set ? worldCity(_draft.tzCity).name : "Not set");
      toggle(list, "Set clock automatically", AutoSync, _draft.autoSync);
      if (_app != nullptr && _app->gpsSupported()) toggle(list, "GPS", Gps, _draft.gps);
      break;
    }
    default:
      message(Icon::CircleCheck, "All set", _draft.name);
      next = "Done";
      break;
  }

  lv_obj_t* foot = box(_body);
  lv_obj_set_size(foot, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(foot, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_ver(foot, theme::space(3), 0);
  lv_obj_set_flex_flow(foot, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(foot, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  if (framed) {
    char progress[12];
    snprintf(progress, sizeof(progress), "%d of %d", _step, Done - 1);
    lv_obj_set_flex_grow(label(foot, Type::Small, Token::TextDim, progress), 1);
  }
  lv_obj_t* go = accentButton(foot, next, nullptr, nullptr);
  lv_obj_remove_state(go, LV_STATE_DISABLED);
  lv_obj_set_size(go, framed ? LV_PCT(40) : LV_PCT(100), theme::ROW_H - theme::space(2));
  onTap(go, Next);
  if (current != nullptr) {
    lv_obj_update_layout(_screen);
    lv_obj_scroll_to_view(current, LV_ANIM_OFF);
  }
}

void SetupScreen::tapped(int id) {
  switch (id) {
    case EditName: _nav->openTextEntry("Name", _draft.name, sizeof(_draft.name) - 1, nameDone, this); return;
    case Zone: _nav->openCityPicker("Time zone", zoneMarked, zonePicked, this); return;
    case AutoSync: _draft.autoSync = !_draft.autoSync; return;
    case Gps: _draft.gps = !_draft.gps; return;
    case Next: break;
    default:
      _draft.preset = id;
      show();
      return;
  }
  if (_step == Done) {
    if (_app != nullptr) _draft.apply(*_app);
    _nav->setupDone();
    return;
  }
  _step++;
  show();
}

bool SetupScreen::nameDone(void* ctx, const char* text) {
  SetupScreen* self = (SetupScreen*)ctx;
  if (!isValidNodeName(text)) {
    self->_nav->toast(text[0] == '\0' ? "Name required" : "Not allowed: [ ] \\ : , ? *");
    return false;
  }
  copyStr(self->_draft.name, sizeof(self->_draft.name), text);
  return true;
}

bool SetupScreen::zoneMarked(void* ctx, int city) { return ((SetupScreen*)ctx)->_draft.tzCity == city; }
void SetupScreen::zonePicked(void* ctx, int city) { ((SetupScreen*)ctx)->_draft.tzCity = city; }

}  // namespace touch
}  // namespace mishmesh

#endif
