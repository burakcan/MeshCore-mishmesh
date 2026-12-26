#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/sound/SoundEngine.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The Messages app's own settings: delivery, alerts, tones and quick replies.
class MessagesSettingsScreen {
public:
  lv_obj_t* build(MessagesService* messages, AppServices* app, sound::SoundEngine* snd, Nav* nav);

private:
  static const int MAX_ROWS = 40;
  enum Pick : uint8_t { Acks, Every, Stop, ChannelTone, DirectTone };

  MessagesService* _svc = nullptr;
  AppServices* _app = nullptr;
  sound::SoundEngine* _snd = nullptr;
  Nav* _nav = nullptr;
  lv_obj_t* _acks = nullptr;
  lv_obj_t* _every = nullptr;
  lv_obj_t* _stop = nullptr;
  lv_obj_t* _channelTone = nullptr;
  lv_obj_t* _directTone = nullptr;
  lv_obj_t* _unread = nullptr;
  Pick _picking = Acks;
  const char* _rows[MAX_ROWS];
  char _labels[8][12];   // repeat-alert choices

  void refresh();
  void pick(Pick what);

  static void backClicked(lv_event_t* e);
  static void toggled(lv_event_t* e);
  static void rowClicked(lv_event_t* e);
  static void picked(void* ctx, int row);
  static void quickClicked(lv_event_t* e);
  static void allReadClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
