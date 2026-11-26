#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/SoundChoices.h>
#include <mishmesh/sound/SoundEngine.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// One chat's settings: notifications (level, sound, screen wake) inline, then
// region, share, clear, mark unread and delete.
class ChatSettingsScreen {
public:
  lv_obj_t* build(MessagesService* messages, AppServices* app, sound::SoundEngine* snd, Nav* nav,
                  const ConvoKey& key);

private:
  static const int MAX_ROWS = 40;

  MessagesService* _svc = nullptr;
  AppServices* _app = nullptr;
  sound::SoundEngine* _snd = nullptr;
  Nav* _nav = nullptr;
  ConvoKey _key = {};
  bool _channel = false;
  lv_obj_t* _level = nullptr;
  lv_obj_t* _sound = nullptr;
  lv_obj_t* _wake = nullptr;
  const char* _rows[MAX_ROWS];

  void refresh();
  SoundChoices sounds() const { return SoundChoices(SoundChoices::Chat, _channel); }

  static void backClicked(lv_event_t* e);
  static void levelClicked(lv_event_t* e);
  static void soundClicked(lv_event_t* e);
  static void wakeClicked(lv_event_t* e);
  static void regionClicked(lv_event_t* e);
  static void shareClicked(lv_event_t* e);
  static void markUnreadClicked(lv_event_t* e);
  static void clearClicked(lv_event_t* e);
  static void deleteClicked(lv_event_t* e);
  static void levelPicked(void* ctx, int row);
  static void soundPicked(void* ctx, int row);
  static void wakePicked(void* ctx, int row);
  static bool regionDone(void* ctx, const char* text);
  static void clearConfirmed(void* ctx);
  static void deleteConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
