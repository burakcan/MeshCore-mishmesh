#include "SettingsCommand.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/applets/settings/SettingsText.h>
#include <mishmesh/core/Actions.h>
#include <mishmesh/core/AppletRegistry.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/MessagesSettings.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/ScreenSleep.h>
#include <mishmesh/core/SleepScreen.h>
#include <mishmesh/core/SoundChoices.h>
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/WakeHome.h>
#include <mishmesh/core/WallpaperUpload.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/core/WorldClock.h>
#include <mishmesh/sound/SoundEngine.h>

namespace mishmesh {

enum Id {
  DARK, SCALE, ROTATE, CONTROLS, SLEEP, WAKE_HOME, SLEEP_FACE, SLEEP_TURN, BRIGHT, BACKLIGHT, LOCK, WALL,
  QUICK_LEFT, QUICK_RIGHT, HOME_A, HOME_B, HOME_C,
  BATT_SHOW, BATT_CAL,
  VOLUME, VOLUME_FINE, TONE_DM, TONE_CH,
  RETRY, RESET_PATH, ACKS, WAKE_MSG, OPEN_UNREAD, NAG, NAG_STOP,
  ADD_ALL, ADD_USERS, ADD_REPEATERS, ADD_ROOMS, ADD_SENSORS, OVERWRITE, NOTIFY_FULL, MAX_HOPS,
  TZ, TZ_OFFSET, HOURS, DATE_FMT, AUTO_TIME, ALARM_TONE, ALARM_VOL, TIMER_TONE, TIMER_VOL,
  SHARE_LOC, GPS, REPEAT, PATH_HASH, BLE, WIFI,
  ID_COUNT
};

struct Row {
  const char* key;
  char kind;
};
static const Row ROWS[ID_COUNT] = {
  {"dark", 'b'}, {"size", 'c'}, {"turn", 'c'}, {"controls", 'c'}, {"sleep", 'c'}, {"wakehome", 'c'},
  {"face", 'c'}, {"faceturn", 'c'}, {"bright", 'c'}, {"light", 'n'}, {"lock", 'b'}, {"wall", 'c'},
  {"left", 'c'}, {"right", 'c'}, {"home1", 'c'}, {"home2", 'c'}, {"home3", 'c'},
  {"batt", 'c'}, {"battcal", 'n'},
  {"vol", 'c'}, {"volume", 'n'}, {"tonedm", 'c'}, {"tonech", 'c'},
  {"retry", 'b'}, {"resetpath", 'b'}, {"acks", 'n'}, {"wakemsg", 'b'}, {"unread", 'b'}, {"nag", 'c'}, {"nagstop", 'c'},
  {"addall", 'b'}, {"addusers", 'b'}, {"addreps", 'b'}, {"addrooms", 'b'}, {"addsens", 'b'},
  {"overwrite", 'b'}, {"full", 'b'}, {"hops", 'n'},
  {"tz", 'c'}, {"tzoff", 'n'}, {"h12", 'b'}, {"date", 'c'}, {"autotime", 'b'},
  {"alarm", 'c'}, {"alarmvol", 'c'}, {"timer", 'c'}, {"timervol", 'c'},
  {"shareloc", 'b'}, {"gps", 'b'}, {"repeat", 'c'}, {"hash", 'c'}, {"ble", 'b'}, {"wifi", 'b'},
};

static const char* const TURNS[] = {"Landscape", "Portrait", "Landscape flipped", "Portrait flipped"};
static const char* const LEVELS[] = {"Low", "Medium", "High"};

// The faces draw with mono widgets, which touch builds do not link.
#ifdef MISHMESH_TOUCH_UI
static bool faceTurns(int) { return false; }
static const char* faceName(int) { return ""; }
static const char* faceTurnName(int) { return ""; }
#else
static bool faceTurns(int face) {
  const SleepScreen* f = sleepScreenAt(face);
  return f != nullptr && f->orient == SleepOrient::Either;
}
static const char* faceName(int i) { return sleepScreenLabel(i); }
static const char* faceTurnName(int i) { return sleepOrientLabels()[i]; }
#endif

static ContactsSettingsRow contactsRow(int id) {
  switch (id) {
    case ADD_ALL:       return ContactsSettingsRow::AutoAddAll;
    case ADD_USERS:     return ContactsSettingsRow::Users;
    case ADD_REPEATERS: return ContactsSettingsRow::Repeaters;
    case ADD_ROOMS:     return ContactsSettingsRow::Rooms;
    case ADD_SENSORS:   return ContactsSettingsRow::Sensors;
    case OVERWRITE:     return ContactsSettingsRow::Overwrite;
    default:            return ContactsSettingsRow::NotifyFull;
  }
}

static SoundChoices toneChoices(int id) {
  if (id == TONE_DM || id == TONE_CH) return SoundChoices(SoundChoices::Global, id == TONE_CH);
  return SoundChoices(SoundChoices::Clock, id == ALARM_TONE);
}

// The i-th app the menu lists, in registration order.
static const AppletRegistration* menuApp(int i) {
  for (const AppletRegistration* r = registeredApplets(); r; r = r->next)
    if (r->placement == Placement::AppMenu && i-- == 0) return r;
  return nullptr;
}

bool SettingsCommand::has(int id) const {
  bool touch = _screen->touch();
  switch (id) {
    case SCALE:       return _screen->scales();
    case ROTATE:      return _screen->turns();
    case CONTROLS:    return _screen->turns() && !touch;
    case SLEEP_FACE:  return _app->sleepScreenSupported();
    case SLEEP_TURN:
      return _app->sleepScreenSupported() && _screen->turns() && faceTurns(_app->sleepScreenIndex());
    case BRIGHT:      return !touch && _app->screenBrightnessSupported();
    case BACKLIGHT: case LOCK: case WALL: case HOME_A: case HOME_B: case HOME_C:
      return touch;
    case QUICK_LEFT: case QUICK_RIGHT:
      return !touch;
    case VOLUME:      return _sound && !_sound->hasFineVolume();
    case VOLUME_FINE: return _sound && _sound->hasFineVolume();
    case GPS:         return _app->gpsSupported();
    case REPEAT:      return _app->repeatFreqCount() > 0;
    case BLE:         return _app->bleSupported();
    case WIFI:        return _app->wifi() != nullptr;
    case RETRY: case RESET_PATH: case ACKS: case WAKE_MSG: case OPEN_UNREAD: case NAG: case NAG_STOP:
      return _messages != nullptr;
    case ADD_ALL: case ADD_USERS: case ADD_REPEATERS: case ADD_ROOMS: case ADD_SENSORS:
    case OVERWRITE: case NOTIFY_FULL: case MAX_HOPS:
      return _contacts != nullptr;
    default:          return true;
  }
}

int SettingsCommand::get(int id) const {
  UiPrefs& ui = uiPrefs();
  switch (id) {
    case DARK:        return ui.darkMode();
    case SCALE:       return ui.uiScale() > 1;
    case ROTATE:      return ui.rotation();
    case CONTROLS:    return ui.inputRotation() + 1;   // INPUT_AUTO is -1
    case SLEEP:       return _app->screenSleepIndex();
    case WAKE_HOME:   return _app->wakeHomeIndex();
    case SLEEP_FACE:  return _app->sleepScreenIndex();
    case SLEEP_TURN:  return _app->sleepOrientation();
    case BRIGHT:      return _app->screenBrightnessIndex();
    case BACKLIGHT:   return ui.backlight();
    case LOCK:        return ui.lockScreen();
    case WALL:        return _app->wallpaperIndex();
    case QUICK_LEFT: case QUICK_RIGHT: {
      const AppletRegistration* cur = ui.quickAction(id == QUICK_LEFT ? UiPrefs::SLOT_LEFT : UiPrefs::SLOT_RIGHT);
      for (int i = 0; menuApp(i); i++)
        if (menuApp(i) == cur) return i;
      return 0;
    }
    case HOME_A: case HOME_B: case HOME_C:
      return ui.touchShortcut(id - HOME_A) + 1;        // SHORTCUT_NONE is -1
    case BATT_SHOW:   return (int)ui.battMode();
    case BATT_CAL:    return _app->batteryCalPercent();
    case VOLUME:      return (int)_sound->volume();
    case VOLUME_FINE: return _sound->volume() == sound::VolumeLevel::Mute ? 0 : ui.volume();
    case TONE_DM: case TONE_CH:
      return toneChoices(id).rowOf(_app->notifyTone(id == TONE_CH));
    case RETRY:       return _messages->getMessagesConfig().autoRetry;
    case RESET_PATH:  return _messages->getMessagesConfig().autoResetPath;
    case ACKS:        return _messages->getMessagesConfig().directAcks;
    case WAKE_MSG:    return _messages->getMessagesConfig().wakeOnMessage;
    case OPEN_UNREAD: return _messages->getMessagesConfig().openAtUnread;
    case NAG:         return repeatOptionIndex(REPEAT_EVERY, REPEAT_EVERY_COUNT, _messages->getMessagesConfig().repeatMins);
    case NAG_STOP:    return repeatOptionIndex(REPEAT_STOP, REPEAT_STOP_COUNT, _messages->getMessagesConfig().repeatStopMins);
    case MAX_HOPS:    return _contacts->getAutoAdd().maxHops;
    case TZ:          return _app->tzCityIndex() + 1;
    case TZ_OFFSET:   return _app->tzOffsetMinutes();
    case HOURS:       return _app->timeFormat12h();
    case DATE_FMT:    return _app->dateFormat();
    case AUTO_TIME:   return _app->autoTimeSync();
    case ALARM_TONE:  return clockService().alarmToneIdx();
    case ALARM_VOL:   return clockService().alarmVolume();
    case TIMER_TONE:  return clockService().timerToneIdx();
    case TIMER_VOL:   return clockService().timerVolume();
    case SHARE_LOC:   return _app->shareLocationInAdvert();
    case GPS:         return _app->gpsEnabled();
    case REPEAT: {
      RadioConfig c = {};
      if (!_app->radioConfig(c)) return 0;
      return repeatRowOf(c, *_app);
    }
    case PATH_HASH:   return _app->pathHashMode();
    case BLE:         return _app->bleEnabled();
    case WIFI:        return _app->wifiEnabled();
    default:          return contactsSettingsToggle(_contacts->getAutoAdd(), contactsRow(id));
  }
}

// v is already in range.
bool SettingsCommand::set(int id, int v) {
  UiPrefs& ui = uiPrefs();
  switch (id) {
    case DARK:
      ui.setDarkMode(v);
      _screen->applyTheme();
      break;
    case SCALE:
      ui.setUiScale(v + 1);
      _screen->applyScale(v + 1);
      break;
    case ROTATE:
      ui.setRotation(v);
      _screen->applyRotation(v);
      _screen->applyInputRotation(ui.effectiveInputRotation());
      break;
    case CONTROLS:
      ui.setInputRotation(v - 1);
      _screen->applyInputRotation(ui.effectiveInputRotation());
      break;
    case SLEEP:       _app->setScreenSleepIndex((uint8_t)v); break;
    case WAKE_HOME:   _app->setWakeHomeIndex((uint8_t)v); break;
    case SLEEP_FACE:  _app->setSleepScreenIndex((uint8_t)v); break;
    case SLEEP_TURN:  _app->setSleepOrientation((uint8_t)v); break;
    case BRIGHT:      _app->setScreenBrightnessIndex((uint8_t)v); break;
    case BACKLIGHT:
      ui.setBacklight(v);
      _screen->applyBacklight(v);
      break;
    case LOCK:        ui.setLockScreen(v); break;
    case WALL:        _screen->applyWallpaper((uint8_t)v); break;
    case QUICK_LEFT: case QUICK_RIGHT:
      ui.setQuickAction(id == QUICK_LEFT ? UiPrefs::SLOT_LEFT : UiPrefs::SLOT_RIGHT, menuApp(v)->label);
      break;
    case HOME_A: case HOME_B: case HOME_C:
      ui.setTouchShortcut(id - HOME_A, v - 1);
      _screen->applyShortcuts();
      break;
    case BATT_SHOW:   ui.setBattMode((UiPrefs::BattMode)v); break;
    case BATT_CAL:    _app->setBatteryCalibration(v); break;
    case VOLUME:      _app->setSoundVolume((uint8_t)v); break;
    case VOLUME_FINE:
      // A fine level rides on the engine's top step.
      _sound->setFineVolume((uint8_t)v);
      if (v > 0) ui.setVolume(v);
      _app->setSoundVolume((uint8_t)(v > 0 ? sound::VolumeLevel::High : sound::VolumeLevel::Mute));
      break;
    case TONE_DM: case TONE_CH:
      _app->setNotifyTone(id == TONE_CH, toneChoices(id).encodedAt(v));
      break;
    case RETRY: case RESET_PATH: case ACKS: case WAKE_MSG: case OPEN_UNREAD: case NAG: case NAG_STOP: {
      MessagesConfig c = _messages->getMessagesConfig();
      if (id == RETRY) c.autoRetry = v;
      else if (id == RESET_PATH) c.autoResetPath = v;
      else if (id == ACKS) c.directAcks = (uint8_t)v;
      else if (id == WAKE_MSG) c.wakeOnMessage = v;
      else if (id == OPEN_UNREAD) c.openAtUnread = v;
      else if (id == NAG) c.repeatMins = REPEAT_EVERY[v];
      else c.repeatStopMins = REPEAT_STOP[v];
      _messages->setMessagesConfig(c);
      break;
    }
    case TZ:
      if (v > 0) _app->setTzCity(v - 1);
      else _app->setTzOffsetMinutes(_app->tzOffsetMinutes());   // keeps today's offset, without DST
      break;
    case TZ_OFFSET:   _app->setTzOffsetMinutes((int16_t)v); break;
    case HOURS:       _app->setTimeFormat12h(v); break;
    case DATE_FMT:    _app->setDateFormat((uint8_t)v); break;
    case AUTO_TIME:   _app->setAutoTimeSync(v); break;
    case ALARM_TONE:  clockService().setAlarmToneIdx((uint8_t)v); break;
    case ALARM_VOL:   clockService().setAlarmVolume((uint8_t)v); break;
    case TIMER_TONE:  clockService().setTimerToneIdx((uint8_t)v); break;
    case TIMER_VOL:   clockService().setTimerVolume((uint8_t)v); break;
    case SHARE_LOC:   _app->setShareLocationInAdvert(v); break;
    case GPS:         _app->setGpsEnabled(v); break;
    case REPEAT: {
      RadioConfig c = {};
      if (!_app->radioConfig(c)) return false;
      RadioDraft d;
      d.load(c, _app->txPowerMax());
      applyRepeatRow(d, v, *_app);
      if (d.dirty) _app->setRadioConfig(d.cfg);
      break;
    }
    case PATH_HASH:   _app->setPathHashMode((uint8_t)v); break;
    case BLE:         _app->setBleEnabled(v); break;
#ifndef NRF52_PLATFORM
    case WIFI:        _app->wifi()->setEnabled(v); break;
#endif
    default: {
      AutoAddConfig c = _contacts->getAutoAdd();
      if (id == MAX_HOPS) c.maxHops = (uint8_t)v;
      else contactsSettingsSetToggle(c, contactsRow(id), v);
      _contacts->setAutoAdd(c);
      break;
    }
  }
  return true;
}

int SettingsCommand::choices(int id) const {
  switch (id) {
    case SCALE:      return 2;
    case ROTATE:     return UiPrefs::ROTATIONS;
    case CONTROLS:   return UiPrefs::ROTATIONS + 1;
    case SLEEP:      return SCREEN_SLEEP_COUNT;
    case WAKE_HOME:  return WAKE_HOME_COUNT;
    case SLEEP_FACE: return SLEEP_SCREEN_COUNT;
    case SLEEP_TURN: return SLEEP_ORIENT_COUNT;
    case BRIGHT:     return 3;
    case WALL:       return WALLPAPER_CHOICES;
    case QUICK_LEFT: case QUICK_RIGHT: {
      int n = 0;
      while (menuApp(n)) n++;
      return n;
    }
    case HOME_A: case HOME_B: case HOME_C:
      return UiPrefs::TOUCH_APP_COUNT + 1;
    case BATT_SHOW:  return 3;
    case VOLUME: case ALARM_VOL: case TIMER_VOL:
      return 4;
    case TONE_DM: case TONE_CH: case ALARM_TONE: case TIMER_TONE:
      return toneChoices(id).count();
    case NAG:        return REPEAT_EVERY_COUNT;
    case NAG_STOP:   return REPEAT_STOP_COUNT;
    case TZ:         return worldCityCount() + 1;
    case DATE_FMT:   return (int)DateFormat::COUNT;
    case REPEAT:     return _app->repeatFreqCount() + 1;
    case PATH_HASH:  return 3;
    default:         return 0;
  }
}

const char* SettingsCommand::choice(int id, int i, char* buf, int cap) const {
  switch (id) {
    case SCALE:      return i ? "Large" : "Standard";
    case ROTATE:     return TURNS[i];
    case CONTROLS:   return i ? TURNS[i - 1] : "Follow the screen";
    case SLEEP:      return screenSleepLabel(i);
    case WAKE_HOME:  return wakeHomeLabel(i);
    case SLEEP_FACE: return faceName(i);
    case SLEEP_TURN: return faceTurnName(i);
    case BRIGHT:     return LEVELS[i];
    case WALL:       return wallpaperName((WallpaperChoice)i);
    case QUICK_LEFT: case QUICK_RIGHT:
      return menuApp(i)->label;
    case HOME_A: case HOME_B: case HOME_C:
      return i ? _screen->touchAppName(i - 1) : "None";
    case BATT_SHOW:  return battModeLabel(i);
    case VOLUME:     return volumeLevelName((uint8_t)i);
    case ALARM_VOL: case TIMER_VOL:
      return ringVolumeName((uint8_t)i);
    case TONE_DM: case TONE_CH: case ALARM_TONE: case TIMER_TONE:
      return toneChoices(id).label(i);
    case NAG:
      repeatIntervalLabel(REPEAT_EVERY[i], buf, (uint16_t)cap);
      return buf;
    case NAG_STOP:
      repeatStopLabel(REPEAT_STOP[i], buf, (uint16_t)cap);
      return buf;
    case TZ:         return i ? worldCity(i - 1).name : "Fixed offset";
    case DATE_FMT: {
      LocalTime t = {};
      t.year = 2026;
      t.month = 12;
      t.day = 31;
      formatDate(buf, cap, t, (DateFormat)i);
      return buf;
    }
    case REPEAT: {
      if (i == 0) return "Off";
      unsigned khz = (unsigned)(_app->repeatFreqMhz(i - 1) * 1000.0f + 0.5f);
      snprintf(buf, cap, "%u.%03u MHz", khz / 1000, khz % 1000);
      return buf;
    }
    case PATH_HASH:  return pathHashLabel((uint8_t)i);
    default:         return "";
  }
}

void SettingsCommand::range(int id, int& lo, int& hi) const {
  lo = 0;
  hi = 1;
  if (ROWS[id].kind == 'c') hi = choices(id) - 1;
  else if (id == BACKLIGHT) { lo = UiPrefs::BACKLIGHT_MIN; hi = 255; }
  else if (id == BATT_CAL) { lo = 50; hi = 150; }
  else if (id == VOLUME_FINE) hi = 100;
  else if (id == ACKS) { lo = 1; hi = 2; }
  else if (id == MAX_HOPS) hi = 64;
  else if (id == TZ_OFFSET) { lo = -720; hi = 840; }
}

// Collects whole lines under a page header that is only known at the end.
class Page {
public:
  Page(char* out, int cap) : _out(out), _cap(cap < SettingsCommand::REPLY_MAX ? cap : SettingsCommand::REPLY_MAX) {}
  bool add(const char* line) {
    int n = (int)strlen(line);
    if (_len + n + 1 >= _cap) return false;
    _out[_len++] = '\n';
    memcpy(_out + _len, line, n);
    _len += n;
    return true;
  }
  void close(int next) {
    char head[HEAD + 1];
    if (next < 0) snprintf(head, sizeof(head), "%-*s", HEAD, "-");
    else snprintf(head, sizeof(head), "%-*d", HEAD, next);
    memcpy(_out, head, HEAD);
    _out[_len] = 0;
  }

private:
  static const int HEAD = 3;
  char* _out;
  int _cap;
  int _len = HEAD;
};

void SettingsCommand::list(int from, char* out, int cap) const {
  Page page(out, cap);
  int id = from < 0 ? 0 : from;
  for (; id < ID_COUNT; id++) {
    if (!has(id)) continue;
    char line[48];
    if (ROWS[id].kind == 'n') {
      int lo, hi;
      range(id, lo, hi);
      snprintf(line, sizeof(line), "%s n %d %d %d", ROWS[id].key, get(id), lo, hi);
    } else {
      snprintf(line, sizeof(line), "%s %c %d", ROWS[id].key, ROWS[id].kind, get(id));
    }
    if (!page.add(line)) break;
  }
  page.close(id < ID_COUNT ? id : -1);
}

// Splits "word rest" at the first space; rest is "" without one.
static const char* splitWord(const char* s, char* word, int cap) {
  int n = 0;
  while (*s && *s != ' ') {
    if (n < cap - 1) word[n++] = *s;
    s++;
  }
  word[n] = 0;
  return *s ? s + 1 : s;
}

static int findKey(const char* key) {
  for (int i = 0; i < ID_COUNT; i++)
    if (strcmp(ROWS[i].key, key) == 0) return i;
  return -1;
}

void SettingsCommand::opts(const char* args, char* out, int cap) const {
  char key[16];
  int i = atoi(splitWord(args, key, sizeof(key)));
  int id = findKey(key);
  Page page(out, cap);
  int n = id >= 0 && has(id) ? choices(id) : 0;
  if (i < 0) i = 0;
  for (; i < n; i++) {
    char buf[32];
    if (!page.add(choice(id, i, buf, sizeof(buf)))) break;
  }
  page.close(i < n ? i : -1);
}

const char* SettingsCommand::change(const char* args) {
  char key[16];
  const char* value = splitWord(args, key, sizeof(key));
  int id = findKey(key);
  if (id < 0 || !has(id)) return "Error: no such setting";
  char* end;
  long v = strtol(value, &end, 10);
  int lo, hi;
  range(id, lo, hi);
  if (end == value || *end || v < lo || v > hi) return "Error: bad value";
  if (get(id) == (int)v) return "OK";
#ifndef NRF52_PLATFORM
  // The screen would quietly show the default in its place.
  if (id == WALL && (WallpaperChoice)v == WallpaperChoice::Custom && !_screen->hasPicture())
    return "Error: no picture on its SD card";
#endif
  if (!set(id, (int)v)) return "Error: not possible";
  _screen->changed();
  return "OK";
}

const char* SettingsCommand::reply(const char* args, char* out, int cap) {
  char word[8], num[8];
  args = splitWord(args, word, sizeof(word));
  const char* text = splitWord(args, num, sizeof(num));
  QuickReplyStore& q = quickReplyStore();
  int i = atoi(num);
  if (!isdigit((unsigned char)num[0])) return "Error: which one?";
  if (strcmp(word, "get") == 0) {
    snprintf(out, cap, "%d %s", q.count(), q.text(i));
    return nullptr;
  }
  bool ok = false;
  if (strcmp(word, "set") == 0) {
    if (strlen(text) > QuickReplyStore::MAX_LEN) return "Error: too long";
    ok = i == q.count() ? q.add(text) : q.set(i, text);
  } else if (strcmp(word, "del") == 0) {
    ok = q.remove(i);
  }
  return ok ? "OK" : "Error: not possible";
}

// No nRF52 has WiFi or a card slot, and their flash is the tight one.
#ifndef NRF52_PLATFORM

const char* SettingsCommand::wifi(const char* args, char* out, int cap) {
  WifiService* w = _app->wifi();
  if (w == nullptr) return "Error: no Wi-Fi here";
  char word[8];
  args = splitWord(args, word, sizeof(word));
  if (strcmp(word, "state") == 0) {
    static const char* const STATES[] = {"off", "searching", "connecting", "connected"};
    char ip[24] = "";
    if (w->online()) w->address(ip, sizeof(ip));
    snprintf(out, cap, "%s\n%s\n%s", STATES[(int)w->state()], w->ssid(), ip);
    return nullptr;
  }
  if (strcmp(word, "scan") == 0) {
    if (!w->enabled()) return "Error: Wi-Fi is off";
    w->scan();
    return "OK";
  }
  if (strcmp(word, "list") == 0) {
    if (w->scanning()) return "...";
    Page page(out, cap);
    int i = atoi(args);
    if (i < 0) i = 0;
    for (; i < w->networkCount(); i++) {
      const WifiNetwork& net = w->network(i);
      char line[48];
      snprintf(line, sizeof(line), "%d %d %s", (net.secure ? 1 : 0) | (net.saved ? 2 : 0) | (net.failed ? 4 : 0),
               net.rssi, net.ssid);
      if (!page.add(line)) break;
    }
    page.close(i < w->networkCount() ? i : -1);
    return nullptr;
  }
  char ssid[33];
  const char* tab = strchr(args, '\t');
  size_t n = tab ? (size_t)(tab - args) : strlen(args);
  if (n == 0 || n >= sizeof(ssid)) return "Error: bad network name";
  memcpy(ssid, args, n);
  ssid[n] = 0;
  if (strcmp(word, "forget") == 0) {
    w->forget(ssid);
    return "OK";
  }
  if (strcmp(word, "join") != 0) return "Error: unknown";
  if (tab == nullptr) return w->joinSaved(ssid) ? "OK" : "Error: not saved";
  if (strlen(tab + 1) > (size_t)WifiService::PASSWORD_MAX) return "Error: password too long";
  if (!w->enabled()) w->setEnabled(true);
  w->join(ssid, tab + 1);
  return "OK";
}

static int base64Value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  return c == '+' ? 62 : c == '/' ? 63 : -1;
}

const char* SettingsCommand::picture(const char* args) {
  WallpaperUpload* up = _screen->picture();
  if (up == nullptr) return "Error: no card slot here";
  WallpaperUpload::Result r = WallpaperUpload::Result::Ok;
  if (args[0] == '+' && args[1] == ' ') {
    uint8_t bytes[REPLY_MAX];
    int n = 0;
    uint32_t acc = 0;
    int bits = 0;
    for (const char* p = args + 2; *p && *p != '='; p++) {
      int v = base64Value(*p);
      if (v < 0) { up->abort(); return "Error: garbled"; }
      acc = (acc << 6) | (uint32_t)v;
      bits += 6;
      if (bits < 8) continue;
      bits -= 8;
      if (n < (int)sizeof(bytes)) bytes[n++] = (uint8_t)(acc >> bits);
    }
    r = up->write(bytes, n);
  } else if (args[0] == '.') {
    r = up->finish();
    if (r == WallpaperUpload::Result::Done) {
      _screen->pictureDone();
      _screen->changed();
    }
  } else if (args[0] == 'x') {
    up->reset();
  } else {
    // A page that went away mid-picture never says so; the next one starts over.
    up->abort();
    r = up->start(args[0], WallpaperUpload::PICTURE_BYTES);
  }
  if (r == WallpaperUpload::Result::Ok || r == WallpaperUpload::Result::Done) return "OK";
  return r == WallpaperUpload::Result::NoCard ? "Error: no SD card" : "Error: the SD card did not take it";
}

#endif

bool SettingsCommand::run(const char* text, char* out, int cap) {
  if (strncmp(text, "mm ", 3) != 0 || _app == nullptr || _screen == nullptr) return false;
  char word[8];
  const char* args = splitWord(text + 3, word, sizeof(word));
  const char* said = "Error: unknown";
  if (strcmp(word, "list") == 0) { list(atoi(args), out, cap); return true; }
  if (strcmp(word, "opts") == 0) { opts(args, out, cap); return true; }
  if (strcmp(word, "set") == 0) said = change(args);
  else if (strcmp(word, "reply") == 0) said = reply(args, out, cap);
#ifndef NRF52_PLATFORM
  else if (strcmp(word, "wifi") == 0) said = wifi(args, out, cap);
  else if (strcmp(word, "pic") == 0) said = picture(args);
#endif
  if (said != nullptr) snprintf(out, cap, "%s", said);
  return true;
}

}  // namespace mishmesh
