#ifdef MISHMESH_TOUCH_UI

#include "SystemInfoScreen.h"
#include "Ui.h"
#include <string.h>

namespace mishmesh {
namespace touch {

using theme::Token;

// Mono's lines read "Heap free: 142.3K"; here the two halves are columns.
static char* splitLine(char* line) {
  char* colon = strstr(line, ": ");
  if (colon == nullptr) return line + strlen(line);
  *colon = '\0';
  return colon + 2;
}

lv_obj_t* SystemInfoScreen::build(AppServices* app, Nav* nav) {
  _app = app;
  lv_obj_t* scr = open(nav, "System info");
  lv_obj_t* list = settingsList(scr);

  SystemStats s;
  if (app != nullptr) app->systemStats(s);
  _lineCount = formatSystemStats(s, _text, SYSSTATS_MAX_LINES);
  for (int i = 0; i < _lineCount; i++) {
    const char* value = splitLine(_text[i]);
    _lines[i] = infoRow(list, _text[i], value);
  }
  char key[65] = {};
  if (app != nullptr) app->selfPublicKeyHex(key, sizeof(key), 32);
  if (key[0]) infoRow(list, "Public key", key);

  groupGap(list);
  setColor(lv_obj_get_child(row(list, "Factory reset (keep identity)", ResetKeep), 0), Token::Danger);
  setColor(lv_obj_get_child(row(list, "Factory reset (full wipe)", ResetAll), 0), Token::Danger);
  watch(1000);
  return scr;
}

void SystemInfoScreen::tick() {
  if (_app == nullptr) return;
  SystemStats s;
  _app->systemStats(s);
  int n = formatSystemStats(s, _text, SYSSTATS_MAX_LINES);
  if (n > _lineCount) n = _lineCount;
  for (int i = 0; i < n; i++) setText(_lines[i], splitLine(_text[i]));
}

void SystemInfoScreen::tapped(int id) {
  _keep = id == ResetKeep;
  _nav->confirm(_keep ? "Reset, keep identity" : "Reset, full wipe",
                _keep ? "Erase data, keep identity. Can't undo." : "Erase all incl. identity. Can't undo.", "Reset",
                resetConfirmed, this);
}

void SystemInfoScreen::resetConfirmed(void* ctx) {
  SystemInfoScreen* self = (SystemInfoScreen*)ctx;
  if (self->_app != nullptr) self->_app->factoryReset(self->_keep);
}

}  // namespace touch
}  // namespace mishmesh

#endif
