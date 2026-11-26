#pragma once

#ifdef MISHMESH_TOUCH_UI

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
  typedef void (*OpenFn)(void* ctx, const ConvoKey& key);
  typedef void (*BackFn)(void* ctx);

  // onSettings is the header gear.
  lv_obj_t* build(MessagesService* messages, AppServices* app, OpenFn onOpen, BackFn onBack, BackFn onSettings,
                  void* ctx);

private:
  MessagesService* _messages = nullptr;
  AppServices* _app = nullptr;
  OpenFn _onOpen = nullptr;
  BackFn _onBack = nullptr;
  BackFn _onSettings = nullptr;
  void* _ctx = nullptr;
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _empty = nullptr;
  VirtualList _list;

  void refresh();
  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  void rowClicked(int index) override;

  static void changed(lv_observer_t* o, lv_subject_t* s);
  static void clockTicked(lv_observer_t* o, lv_subject_t* s);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
};

}  // namespace touch
}  // namespace mishmesh

#endif
