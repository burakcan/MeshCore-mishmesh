#pragma once

#include <stdint.h>
#include <mishmesh/core/Applet.h>
#include <mishmesh/core/ContactsService.h>
#include <mishmesh/core/MessagesService.h>

namespace mishmesh {

class WallpaperUpload;

// The screen side of a setting: what this board's panel can do, and making a
// change show at once. The UiPrefs value is already saved when an apply call
// runs. The defaults describe a panel with nothing to choose.
struct SettingsScreen {
  virtual ~SettingsScreen() {}
  virtual bool touch() const { return false; }
  virtual bool scales() const { return false; }
  virtual bool turns() const { return false; }
  virtual void applyScale(int) {}
  virtual void applyRotation(int) {}
  virtual void applyInputRotation(int) {}
  virtual void applyTheme() {}
  virtual void applyBacklight(int) {}
  virtual void applyWallpaper(uint8_t) {}       // saves it too
  virtual void applyShortcuts() {}
  virtual const char* touchAppName(int) const { return ""; }
  // Receives a custom wallpaper; nullptr on a board without a card slot.
  virtual WallpaperUpload* picture() { return nullptr; }
  virtual void pictureDone() {}
  // One is there for the way the screen is turned now.
  virtual bool hasPicture() { return false; }
  virtual void changed() {}
};

// On-device settings as text commands, for a configurator on the companion
// link. A reply fits one frame, so lists come in pages: the first line is the
// index to ask for next, or "-" at the end.
//
//   mm list <from>        lines of "key kind value [min max]"; only what this
//                         board has. kind: b switch, c choice, n number
//   mm opts <key> <from>  a choice's names, one per line, in value order
//   mm set <key> <value>
//   mm reply get|set|del <i> [text]        quick replies; set at the end adds
//   mm wifi state|scan|list <from>|join <ssid>\t<password>|forget <ssid>
//   mm pic l|p            start the landscape or portrait picture
//   mm pic + <base64>     its next bytes, in order
//   mm pic .              it is complete; mm pic x gives up
//
// set and the actions answer "OK" or "Error: why".
class SettingsCommand {
public:
  static const int REPLY_MAX = 160;

  void begin(const AppletContext& ctx, SettingsScreen* screen) {
    _app = ctx.app;
    _contacts = ctx.contacts;
    _messages = ctx.messages;
    _sound = ctx.sound;
    _screen = screen;
  }
  // False, with reply untouched, when text is not an "mm" command. cap must be
  // over REPLY_MAX.
  bool run(const char* text, char* reply, int cap);

private:
  AppServices* _app = nullptr;
  ContactsService* _contacts = nullptr;
  MessagesService* _messages = nullptr;
  sound::SoundEngine* _sound = nullptr;
  SettingsScreen* _screen = nullptr;

  bool has(int id) const;
  int get(int id) const;
  bool set(int id, int v);
  int choices(int id) const;
  const char* choice(int id, int i, char* buf, int cap) const;
  void range(int id, int& lo, int& hi) const;

  void list(int from, char* out, int cap) const;
  void opts(const char* args, char* out, int cap) const;
  const char* change(const char* args);
  const char* reply(const char* args, char* out, int cap);
  const char* wifi(const char* args, char* out, int cap);
  const char* picture(const char* args);
};

}  // namespace mishmesh
