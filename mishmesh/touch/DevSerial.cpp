#if defined(MISHMESH_TOUCH_UI) && defined(MISHMESH_FRAME_PROFILE)

#include "TouchShell.h"
#include "DevFakes.h"
#include "State.h"
#include "Theme.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <mishmesh/core/ChatList.h>
#include <mishmesh/core/MessagesService.h>
#include <mishmesh/core/SdCard.h>
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/Wifi.h>
#include <mishmesh/core/WorldClock.h>

namespace mishmesh {
namespace touch {

// Dev builds only, and never with the USB companion env: these share Serial
// with the app link.
//   SOAK    open/close Messages, threads, compose, settings, banners, alerts and sheets;
//           report the LVGL pool
//   FLING   scroll the open Messages list to the end and back
//   SHOT    dump the last frame; REDRAW  draw it all again, to compare with a scrolled one; LAYOUT  coordinates of the screen's children
//   BANNER, MODAL, SHEET, CONFIRM  show one, to look at; TAP / HOLD x y  a short / long touch
//   HOME  back to it from anywhere; APP n  open an app; SECTION n  a settings page; OPEN n  a ScreenId, for the first channel; KIND n  the first contact of a kind; REPEATER  a synthetic one that
//   answers, from its login; REMOTE page section  one of its pages; SETUP  first-boot setup; TOAST  show one
//   THREAD100  a synthetic full thread; KBD xx  keyboard layout code
//   ESC  the Back button, to whatever has it; WAKE  wake the panel; SCROLLEND  scroll the screen's list to its end
//   DRAG y1 y2  a vertical swipe at x 160
//   WALL n  set and save wallpaper n; WALLT  redraw it now, print timing and heap
//   WALLSHOW 0|1|off  the sharp / blurred buffer over everything, for a SHOT
//   WALLSAVE  write the sharp buffer (shade and all) as this orientation's custom file; SD  card state
//   WALLPICK  open the wallpaper picker; LOCK  sleep and wake onto the lock screen
//   WALLUP  open the upload screen; HEAP  free internal and PSRAM heap
static void settle(uint32_t ms);

static FakeChats s_fakeChats;
static FakeServer s_fakeServer;
static ContactsService* s_realContacts = nullptr;   // while the synthetic repeater stands in

bool TouchShell::devOpen(const char* line) {
  if (strcmp(line, "MESSAGES") == 0) push(ScreenId::Messages);
  else if (strcmp(line, "APPS") == 0) _appDrawer.open();
  else if (strncmp(line, "APP ", 4) == 0) openApp((apps::App)atoi(line + 4));
  else if (strncmp(line, "SECTION ", 8) == 0) openSettingsSection((SettingsSection)atoi(line + 8));
  else if (strncmp(line, "OPEN ", 5) == 0) {
    _chatSvc = _messages;
    _targetKey = channelKey(0);
    push((ScreenId)atoi(line + 5));
  }
  else if (strncmp(line, "KIND ", 5) == 0) {
    // The first contact of a kind: 1 user, 2 repeater, 3 room, 4 sensor.
    ContactView v;
    if (_contacts != nullptr && _contacts->getByKind((ContactKind)atoi(line + 5), 0, v)) openContact(v.pubKey);
  }
  else if (strcmp(line, "REPEATER") == 0) {
    s_realContacts = _contacts;
    _contacts = &s_fakeServer;
    openServer(s_fakeServer.key);
  }
  else if (strncmp(line, "REMOTE ", 7) == 0) {
    int page = 0, section = 0;
    if (sscanf(line + 7, "%d %d", &page, &section) >= 1) openRemote((RemotePage)page, section);
  }
  else if (strcmp(line, "SETUP") == 0) {
    _setup.begin(_app);
    push(ScreenId::Setup);
  }
  else if (strcmp(line, "TOAST") == 0) toast("Contact added");
  else if (strcmp(line, "GAME") == 0) {
    if (_stack[_depth - 1] != ScreenId::Game2048) push(ScreenId::Game2048);
    Serial.println("GAME ok");
  }
  else if (strncmp(line, "GAMEFILL ", 9) == 0) {
    _game2048.devFill(atoi(line + 9));
    Serial.println("GAMEFILL ok");
  }
  else if (strcmp(line, "MESSAGES64") == 0) openTestList();
  else if (strcmp(line, "THREAD100") == 0) {
    _threadSvc = &s_fakeChats;
    _threadKey = channelKey(0);
    push(ScreenId::Thread);
  }
  else if (strcmp(line, "BACK") == 0) pop();
  else if (strcmp(line, "HOME") == 0) {
    s_fakeServer.loggedIn = false;
    if (s_realContacts != nullptr) _contacts = s_realContacts;
    s_realContacts = nullptr;
    _appDrawer.closeNow();
    _drawer.closeNow();
    if (_stack[_depth - 1] == ScreenId::Setup) setupDone();
    else if (_depth > 1) back(_depth - 1);
  }
  else if (strcmp(line, "DRAWER") == 0) _drawer.open();
  else if (strcmp(line, "TEXT") == 0)
    openTextEntry("Text", "", 64, [](void*, const char*) { return true; }, nullptr);
  else if (strcmp(line, "BANNER") == 0) {
    ChatRow row;
    if (_messages != nullptr && chatRowAt(*_messages, 0, row)) showMessageAlert(row.key, MsgAlert::Banner);
  }
  else if (strcmp(line, "MODAL") == 0) showContactsFull(350, 350);
  else if (strcmp(line, "SHEET") == 0) {
    static const char* const ROWS[] = {"Reply", "Resend", "Delete", "Heard Repeats"};
    openSheet(ROWS, 4, nullptr, nullptr);
  }
  else if (strcmp(line, "CONFIRM") == 0) confirm("Delete message?", "It is removed from this device only.", "Delete", nullptr, nullptr);
  else return false;
  return true;
}

bool TouchShell::devInput(const char* line) {
  if (strcmp(line, "BACKS") == 0) {
    // BACK, timed through the slide.
    lvPortStatsReset();
    pop();
    settle(SLIDE_MS + 100);
    lvPortStatsPrint("BACK");
  }
  else if (strncmp(line, "TAPS ", 5) == 0) {
    // TAP, timed through whatever slide it starts.
    int x = 0, y = 0;
    if (sscanf(line + 5, "%d %d", &x, &y) == 2) {
      lvPortStatsReset();
      lvPortFakeTouch(true, x, y);
      settle(80);
      lvPortFakeTouch(false, x, y);
      settle(SLIDE_MS + 100);
      lvPortStatsPrint("TAP");
    }
  }
  else if (strcmp(line, "ESC") == 0) lv_obj_send_event(lv_group_get_focused(_keys), LV_EVENT_CANCEL, nullptr);
  else if (strcmp(line, "NOSLEEP") == 0) _autoOffMs = 0;
  else if (strcmp(line, "WAKE") == 0) {
    // Counts as input even when already awake, so scripted runs never sleep.
    userWake(millis());
    _lastInputMs = millis();
    lv_display_trigger_activity(nullptr);
  }
  else if (strcmp(line, "SCROLLEND") == 0) {
    lv_obj_t* list = lv_obj_get_child(lv_screen_active(), 1);
    if (list != nullptr) lv_obj_scroll_to_y(list, LV_COORD_MAX, LV_ANIM_OFF);
  }
  else if (strncmp(line, "DRAG ", 5) == 0 || strncmp(line, "DRAGHOLD ", 9) == 0) {
    // "DRAG y1 y2" moves straight down or up at x 160; "DRAG x1 y1 x2 y2"
    // goes anywhere (the lock's slider). Either takes ~200 ms. DRAGHOLD
    // keeps the finger down at the end, for a SHOT of a half-pulled sheet.
    bool hold = line[4] == 'H';
    int a = 0, b = 0, c = 0, d = 0;
    int n = sscanf(line + (hold ? 9 : 5), "%d %d %d %d", &a, &b, &c, &d);
    if (n == 2) {
      d = b;
      b = a;
      a = c = 160;
    }
    if (n == 2 || n == 4) {
      lvPortStatsReset();
      for (int i = 0; i <= 12; i++) {
        lvPortFakeTouch(true, a + (c - a) * i / 12, b + (d - b) * i / 12);
        settle(16);
      }
      if (hold) {
        settle(100);
        return true;
      }
      lvPortFakeTouch(false, c, d);
      // Through a sheet's snap, so the stats cover the whole gesture.
      settle(250);
      lvPortStatsPrint("DRAG");
    }
  }
  else if (strncmp(line, "TAP ", 4) == 0 || strncmp(line, "HOLD ", 5) == 0) {
    bool hold = line[0] == 'H';
    int x = 0, y = 0;
    if (sscanf(line + (hold ? 5 : 4), "%d %d", &x, &y) == 2) {
      lvPortFakeTouch(true, x, y);
      settle(hold ? 800 : 80);
      lvPortFakeTouch(false, x, y);
    }
  }
  else if (strncmp(line, "ROT ", 4) == 0) {
    // Port only: screens keep their landscape layout until rebuilt.
    int q = 0;
    if (sscanf(line + 4, "%d", &q) == 1) {
      bool ok = lvPortSetRotation(q);
      Serial.printf("ROT %d %s %ldx%ld\n", q, ok ? "ok" : "fail", (long)lv_display_get_horizontal_resolution(nullptr),
                    (long)lv_display_get_vertical_resolution(nullptr));
    } else {
      Serial.println("ROT bad");
    }
  }
  else if (strcmp(line, "LOCK") == 0) {
    sleep(millis());
    wake(millis(), true);
  }
  else return false;
  return true;
}

bool TouchShell::devProbe(const char* line) {
  if (strcmp(line, "SOAK") == 0) soak();
  else if (strcmp(line, "FLING") == 0) fling();
#ifdef MISHMESH_LV_PROFILE
  else if (strcmp(line, "PROF") == 0) {
    // Run on the open synthetic list (MESSAGES64): profiles a scroll frame.
    lv_obj_t* list = lv_obj_get_child(lv_screen_active(), 1);
    settle(300);
    lv_obj_scroll_by(list, 0, -100, LV_ANIM_OFF);
    lv_refr_now(nullptr);
    lv_profiler_builtin_set_enable(true);
    for (int i = 0; i < 2; i++) {
      lv_obj_scroll_by(list, 0, -8, LV_ANIM_OFF);
      lv_refr_now(nullptr);
    }
    lv_profiler_builtin_set_enable(false);
    Serial.println("PROF BEGIN");
    lv_profiler_builtin_flush();
    Serial.println("PROF END");
  }
#endif
  else if (strncmp(line, "KBD ", 4) == 0 && _storage != nullptr) {
    _storage->save("kbdl", (const uint8_t*)line + 4, (uint8_t)strlen(line + 4));
  }
  else if (strncmp(line, "AUTOTIME ", 9) == 0 && _app != nullptr) _app->setAutoTimeSync(line[9] == '1');
  else if (strcmp(line, "TIME") == 0 && _app != nullptr) {
    uint32_t now = _app->epochSeconds();
    int city = _app->tzCityIndex();
    int16_t off = _app->tzOffsetMinutes();
    LocalTime u = applyTz(now, 0), l = applyTz(now, off);
    Serial.printf("TIME utc %lu %04d-%02d-%02d %02d:%02d:%02d\n", (unsigned long)now, u.year, u.month,
                  u.day, u.hour, u.minute, u.second);
    Serial.printf("TIME zone %d %s off %d base %d auto %d wifi %d\n", city,
                  city >= 0 ? worldCity(city).name : "fixed", off,
                  city >= 0 ? worldCity(city).baseOffsetMin : off, _app->autoTimeSync() ? 1 : 0,
                  _app->wifiOnline() ? 1 : 0);
    Serial.printf("TIME rtc %s\n", _app->rtcChip() ? _app->rtcChip() : "none");
    Serial.printf("TIME local %04d-%02d-%02d %02d:%02d:%02d\n", l.year, l.month, l.day, l.hour, l.minute,
                  l.second);
  }
  else if (strcmp(line, "WIFISCAN") == 0 && _app != nullptr && _app->wifi() != nullptr) {
    _app->wifi()->setEnabled(true);
    _app->wifi()->scan();
  }
  else if (strcmp(line, "SHOT") == 0) lvPortDumpFrame(Serial);
  else if (strcmp(line, "REDRAW") == 0) lv_obj_invalidate(lv_screen_active());
  else if (strcmp(line, "HEAP") == 0) {
    Serial.printf("HEAP internal %u (largest %u, min %u) psram %u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  }
  else if (strcmp(line, "SD") == 0) {
    SdCard* sd = _app != nullptr ? _app->sdCard() : nullptr;
    static const char* const STATES[] = {"nocard", "inserted", "ready", "unreadable"};
    if (sd == nullptr) {
      Serial.println("SD none");
    } else {
      SdState before = sd->state();
      uint32_t t0 = millis();
      bool ok = sd->mount();
      Serial.printf("SD %s -> %s (%lu ms) total %lu KB free %lu KB\n", STATES[(int)before],
                    STATES[(int)sd->state()], (unsigned long)(millis() - t0),
                    (unsigned long)(ok ? sd->totalBytes() / 1024 : 0), (unsigned long)(ok ? sd->freeBytes() / 1024 : 0));
    }
  }
  else if (strcmp(line, "LAYOUT") == 0) {
    lv_obj_t* scr = lv_screen_active();
    for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
      lv_area_t a;
      lv_obj_get_coords(lv_obj_get_child(scr, i), &a);
      Serial.printf("LAYOUT %lu %d,%d %d,%d\n", (unsigned long)i, a.x1, a.y1, a.x2, a.y2);
    }
  }
  else return false;
  return true;
}

bool TouchShell::devWallpaper(const char* line) {
  if (strcmp(line, "WALLPICK") == 0) openWallpaper();
  else if (strcmp(line, "WALLUP") == 0) openWallpaperUpload();
  else if (strncmp(line, "WALL ", 5) == 0 || strcmp(line, "WALLT") == 0) {
    if (line[4] == ' ') setWallpaper(wallpaperFromIndex(atoi(line + 5)));
    else redrawWallpaper();
    Wallpaper::Timing t = wallpaper().timing();
    Serial.printf("WALL %s shown %s %ldx%ld draw %lu blur %lu ms\n", wallpaperName(wallpaper().choice()),
                  wallpaperName(wallpaper().shown()), (long)lv_display_get_horizontal_resolution(nullptr),
                  (long)lv_display_get_vertical_resolution(nullptr), (unsigned long)t.drawMs,
                  (unsigned long)t.blurMs);
    Serial.printf("WALL heap internal %u (largest %u) psram %u\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  }
  else if (strncmp(line, "WALLSHOW ", 9) == 0) {
    static lv_obj_t* shown = nullptr;
    if (shown != nullptr) lv_obj_delete(shown);
    shown = nullptr;
    if (line[9] != 'o' && wallpaper().has()) {
      shown = lv_image_create(lv_layer_sys());
      lv_obj_set_pos(shown, 0, 0);
      lv_image_set_src(shown, line[9] == '1' ? wallpaper().blurred() : wallpaper().sharp());
    }
    Serial.println(shown != nullptr ? "WALLSHOW on" : "WALLSHOW off");
  }
  else if (strcmp(line, "WALLSAVE") == 0) {
    SdCard* sd = _app != nullptr ? _app->sdCard() : nullptr;
    const lv_image_dsc_t* img = wallpaper().has() ? wallpaper().sharp() : nullptr;
    bool portrait = img != nullptr && img->header.h > img->header.w;
    uint32_t t0 = millis();
    int f = img != nullptr && sd != nullptr && sd->mount() ? sd->openWrite(customWallpaperTmpPath(portrait)) : -1;
    bool ok = f >= 0;
    for (uint32_t off = 0; ok && off < img->data_size; off += 4096) {
      int n = img->data_size - off < 4096 ? (int)(img->data_size - off) : 4096;
      ok = sd->write(f, img->data + off, n) == n;
    }
    if (f >= 0) sd->close(f);
    ok = ok && sd->rename(customWallpaperTmpPath(portrait), customWallpaperPath(portrait));
    wallpaper().customChanged();
    Serial.printf("WALLSAVE %s %s %lu ms\n", customWallpaperPath(portrait), ok ? "ok" : "fail",
                  (unsigned long)(millis() - t0));
  }
  else return false;
  return true;
}

void TouchShell::pollDevSerial() {
  static char line[32];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch != '\n' && ch != '\r') {
      if (len < sizeof(line) - 1) line[len++] = ch;
      continue;
    }
    line[len] = '\0';
    len = 0;
    if (!devOpen(line) && !devInput(line) && !devProbe(line)) devWallpaper(line);
  }
}

// Lets each step finish its animation before the next one starts.
static void settle(uint32_t ms) {
  uint32_t until = millis() + ms;
  while ((int32_t)(until - millis()) > 0) {
    lv_timer_handler();
    delay(5);
  }
}

void TouchShell::openTestList() {
  if (_depth >= MAX_DEPTH) return;
  _stack[_depth++] = ScreenId::Messages;
  load(_messagesScreen.build(&s_fakeChats, _app, this), LV_SCREEN_LOAD_ANIM_MOVE_LEFT);
}

void TouchShell::soak() {
  lv_mem_monitor_t before, after;
  settle(300);
  lv_mem_monitor(&before);
  ConvoKey key = {};
  ChatRow row;
  if (_messages != nullptr && chatRowAt(*_messages, 0, row)) key = row.key;
  for (int i = 0; i < 50; i++) {
    push(ScreenId::Messages);
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
  }
  for (int i = 0; i < 20; i++) {
    showMessageAlert(key, MsgAlert::Banner);
    settle(50);
    _overlays.closeBanner();
  }
  for (int i = 0; i < 10; i++) {
    _overlays.alert("Soak", "");
    settle(50);
    _overlays.closeDialog();
  }
  static const char* const ROWS[] = {"One", "Two", "Three"};
  for (int i = 0; i < 20; i++) {
    _threadSvc = &s_fakeChats;
    _threadKey = channelKey(0);
    push(ScreenId::Thread);
    settle(SLIDE_MS + 60);
    openSheet(ROWS, 3, nullptr, nullptr);
    settle(50);
    openCompose(_threadKey, "");
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openChatSettings(_threadKey);
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    push(ScreenId::Contacts);
    settle(SLIDE_MS + 60);
    ContactView cv;
    if (_contacts != nullptr && _contacts->contactAt(0, cv)) {
      openContact(cv.pubKey);
      settle(SLIDE_MS + 60);
      pop();
      settle(SLIDE_MS + 60);
    }
    openDiscover();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openContactsSettings();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    openMessagesSettings();
    settle(SLIDE_MS + 60);
    openQuickReplies();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    pop();
    settle(SLIDE_MS + 60);
    static const ScreenId REST[] = {ScreenId::Advert, ScreenId::Airtime, ScreenId::About, ScreenId::Settings,
                                    ScreenId::SystemInfo, ScreenId::JoinChannel, ScreenId::Clock,
                                    ScreenId::Repeater};
    for (ScreenId id : REST) {
      push(id);
      toast("Soak");
      settle(SLIDE_MS + 60);
      pop();
      settle(SLIDE_MS + 60);
    }
  }
  settle(3000);   // past the last toast
  lv_mem_monitor(&after);
  Serial.printf("SOAK free_before=%u free_after=%u frag=%u%%\n",
                (unsigned)before.free_size, (unsigned)after.free_size, (unsigned)after.frag_pct);
}

void TouchShell::fling() {
  lv_obj_t* scr = lv_screen_active();
  if (lv_obj_get_child_count(scr) < 2) return;
  lv_obj_t* list = lv_obj_get_child(scr, 1);
  lv_obj_update_layout(list);
  Serial.printf("FLING bottom=%ld rows=%lu\n", (long)lv_obj_get_scroll_bottom(list),
                (unsigned long)lv_obj_get_child_count(list));
  // A finger dragging at ~8 px per 16 ms, through LVGL's input path, then
  // let go so momentum carries on. A list opened at its end (a thread) is
  // dragged down, toward older items.
  lvPortStatsReset();
  bool down = lv_obj_get_scroll_bottom(list) == 0;
  int step = down ? 8 : -8;
  int y = down ? 60 : 180;   // clear of a header or bottom bar
  for (int i = 0; i < 20; i++, y += step) {
    lvPortFakeTouch(true, 160, y);
    settle(16);
  }
  lvPortFakeTouch(false, 160, y);
  settle(1500);
  lvPortStatsPrint("DRAG");
  lvPortStatsReset();
  lv_obj_scroll_by(list, 0, -lv_obj_get_scroll_bottom(list), LV_ANIM_ON);
  settle(1500);
  lv_obj_scroll_to_y(list, 0, LV_ANIM_ON);
  settle(1500);
  lvPortStatsPrint("FLING");
}

}  // namespace touch
}  // namespace mishmesh

#endif
