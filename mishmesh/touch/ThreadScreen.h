#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Nav.h"
#include "VirtualList.h"
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/ThreadLogic.h>
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// One conversation. Bubbles are pooled rows of a variable-height VirtualList;
// each message's bubble size is measured once and cached, so scrolling never
// re-wraps text.
class ThreadScreen : private VirtualList::Source {
public:
  lv_obj_t* build(MessagesService* messages, AppServices* app, Nav* nav, const ConvoKey& key,
                  const char* fallbackName = nullptr);

private:
  static const int MAX = VirtualList::MAX_ITEMS;

  MessagesService* _svc = nullptr;
  AppServices* _app = nullptr;
  Nav* _nav = nullptr;
  ConvoKey _key = {};
  lv_obj_t* _screen = nullptr;
  lv_obj_t* _jump = nullptr;
  VirtualList _list;

  // Per message: item height (with the unread divider and caption), bubble
  // width and height.
  int16_t _itemH[MAX];
  int16_t _bubbleW[MAX];
  int16_t _bubbleH[MAX];
  int _measured = 0;
  uint32_t _firstStamp = 0;   // oldest message's time: changes when the log rotates
  uint32_t _newestStamp = 0;  // newest message's time: where it went tells what arrived
  int _divider = -1;          // first unread message when the chat was opened
  bool _unseenBelow = false;  // a message arrived below the view and was not seen yet
  bool _pinPending = false;   // a resize is in progress; see listResized()
  bool _pinBottom = false;

  int _actionIndex = -1;      // follows the message when the log rotates; -1 once dropped
  MsgActions _actions;
  const char* _actionLabels[4];

  int textWidth() const;
  void measure(int index, const MessageView& m);
  void remeasure();
  void noteEnds();
  int findNewest(int n) const;
  void refresh();
  void updateJump();
  void onAction(int row);

  lv_obj_t* makeRow(lv_obj_t* parent) override;
  bool fillRow(lv_obj_t* row, int index) override;
  int itemHeight(int index) override { return index < _measured ? _itemH[index] : -1; }

  static void measured(void* ctx, int index, const MessageView& m);
  static void changed(lv_observer_t* o, lv_subject_t* s);
  static void scrolled(lv_event_t* e);
  static void listResized(lv_event_t* e);
  static void pinAfterResize(lv_timer_t* t);
  static void deleted(lv_event_t* e);
  static void backClicked(lv_event_t* e);
  static void settingsClicked(lv_event_t* e);
  static void writeClicked(lv_event_t* e);
  static void quickClicked(lv_event_t* e);
  static void jumpClicked(lv_event_t* e);
  static void longPressed(lv_event_t* e);
  static void quickPicked(void* ctx, int row);
  static void actionPicked(void* ctx, int row);
  static void deleteConfirmed(void* ctx);
};

}  // namespace touch
}  // namespace mishmesh

#endif
