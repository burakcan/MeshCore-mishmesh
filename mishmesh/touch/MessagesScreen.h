#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "NewChatFlow.h"
#include "VirtualList.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The conversation list. It follows state::messagesChanged() and refills the
// rows in place, so the scroll position survives new messages.
class MessagesScreen : private VirtualList::Source {
public:
  lv_obj_t* build(MessagesService* messages, AppServices* app, Nav* nav);

private:
  MessagesService* _messages = nullptr;
  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  NewChatFlow _newChat;
  ConvoKey _heldKey = {};
  int _heldFirst = 0;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _empty = nullptr;
  VirtualList _list;

  void refresh();
  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  void rowClicked(int index) override;
  bool rowHeld(int index) override;
  static void heldPicked(void* ctx, int row);
  static void deleteConfirmed(void* ctx);

  static void changed(lv_observer_t* o, lv_subject_t* s);
  static void clockTicked(lv_observer_t* o, lv_subject_t* s);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void newClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
