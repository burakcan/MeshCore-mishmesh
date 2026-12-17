#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/MessageStore.h>
#include <mishmesh/core/WallpaperArt.h>

namespace mishmesh {
namespace touch {

// Hub order follows mono's Settings app.
enum class SettingsSection : uint8_t {
  Home, Display, Battery, Contacts, Messages, Advert, Radio, Wifi, Time, Experimental, SystemInfo
};

// Pages of a logged-in repeater. Fields shows one of the shared catalog's
// field sections (core/RemoteCatalog.h).
enum class RemotePage : uint8_t { Status, Console, Fields, Radio, AccessControl, Regions, Identity, Neighbors };

// What a screen may ask of the shell: navigation and the shared overlays.
// Keeps screens from depending on the shell's stack and focus bookkeeping.
struct Nav {
  typedef void (*PickFn)(void* ctx, int row);
  typedef void (*ConfirmFn)(void* ctx);
  // Returning false keeps the entry open with what was typed.
  typedef bool (*TextFn)(void* ctx, const char* text);
  // One spinning column of a wheel picker: min..max, or names[0..max-min]
  // when names is set. pad2 shows 5 as "05".
  struct WheelColumn {
    int16_t min, max, value;
    const char* unit;
    const char* const* names;
    bool pad2;
  };
  typedef void (*WheelFn)(void* ctx, const int16_t* values);
  // marked: whether city i shows a check (the current zone, cities added).
  typedef bool (*CityMarkFn)(void* ctx, int city);
  typedef void (*CityFn)(void* ctx, int city);
  // The view is only valid during the call.
  typedef void (*ContactFn)(void* ctx, const ContactView& v);

  virtual ~Nav() {}
  // Pops levels screens (2 from a chat's settings lands on the Messages list).
  virtual void back(int levels = 1) = 0;
  // The next screen opened takes this one's place, so Back skips it.
  virtual void replace() = 0;
  // Compose for k, starting from the kept draft with seed in front of it.
  virtual void openCompose(const ConvoKey& k, const char* seed) = 0;
  virtual void openPath(const ConvoKey& k, int msgIndex) = 0;
  // A list sliding up from the bottom; picking a row closes it first.
  // checked marks the current choice, -1 for none.
  virtual void openSheet(const char* const* rows, int n, PickFn pick, void* ctx, int checked = -1) = 0;
  // Cancel / action dialog for something that cannot be undone (the action
  // button is the danger color); fn runs only on the action.
  virtual void confirm(const char* title, const char* body, const char* action, ConfirmFn fn,
                       void* ctx) = 0;
  virtual void alert(const char* title, const char* body) = 0;
  // A line that shows for a moment and needs no answer.
  virtual void toast(const char* text) = 0;
  // App data changed outside the usual tick (a chat deleted): refresh now.
  virtual void changed() = 0;
  virtual void openChatSettings(const ConvoKey& k) = 0;
  virtual void openMessagesSettings() = 0;
  virtual void openShare(const ConvoKey& k) = 0;
  virtual void openQuickReplies() = 0;
  // name titles a chat that has no messages yet.
  virtual void openChat(const ConvoKey& k, const char* name) = 0;
  virtual void openContact(const uint8_t* pubKey) = 0;
  virtual void openTelemetry(const uint8_t* pubKey) = 0;
  // Logs in to a room or repeater if needed, then opens its chat or its
  // management screen.
  virtual void openServer(const uint8_t* pubKey) = 0;
  virtual void openRepeater(const uint8_t* pubKey) = 0;
  // About the repeater opened last. section is a remoteSection() index.
  virtual void openRemote(RemotePage page, int section = 0) = 0;
  virtual void openDiscover() = 0;
  // Contacts of one kind; pick decides what follows (back() or replace()).
  virtual void openContactPicker(const char* title, ContactKind kind, ContactFn pick, void* ctx) = 0;
  virtual void openJoinChannel() = 0;
  virtual void openContactsSettings() = 0;
  virtual void openWifi() = 0;
  // A text field over the keyboard, or a number pad; done gets the text when
  // Done is tapped.
  virtual void openTextEntry(const char* title, const char* initial, int maxBytes, TextFn done, void* ctx,
                             bool number = false) = 0;
  // Up to WheelScreen::MAX_COLUMNS columns; done gets the picked values and
  // the wheel closes after it.
  virtual void openWheel(const char* title, const WheelColumn* cols, int n, WheelFn done, void* ctx) = 0;
  // The WorldClock city table; the picker closes after pick.
  virtual void openCityPicker(const char* title, CityMarkFn marked, CityFn pick, void* ctx) = 0;
  virtual void openClockSettings() = 0;
  virtual void openPomodoroSetup() = 0;
  virtual void openSettingsSection(SettingsSection s) = 0;
  // First-boot setup is over: home, from now on.
  virtual void setupDone() = 0;
  // The dark-mode pref changed: restyle what is on screen.
  virtual void applyTheme() = 0;
  virtual void openWallpaper() = 0;
  // Saves c and redraws the wallpaper now, under a busy cover. Also how a
  // finished upload switches to Custom.
  virtual void setWallpaper(WallpaperChoice c) = 0;
  virtual void openWallpaperUpload() = 0;
#ifdef MISHMESH_TOUCH_ROTATION
  // A UiPrefs rotation choice. Saved now, turned on the next LVGL pass: the
  // turn re-lays out and reparents objects, the tapped one included.
  virtual void setRotation(int quarters) = 0;
#endif
};

}  // namespace touch
}  // namespace mishmesh

#endif
