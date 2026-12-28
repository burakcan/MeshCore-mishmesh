#include "SimServices.h"
#include <algorithm>
#include <mishmesh/core/AppletRegistry.h>
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/MsgNotify.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/sound/Sounds.h>

// The page jumps straight to a screen, which the shells do not offer.
#define private public
#ifdef MISHMESH_TOUCH_UI
  #include "TouchShell.h"
#else
  #include "MonoShell.h"
  #include <mishmesh/applets/MessageThreadApplet.h>
#endif
#undef private
#include "ShellSettings.h"
#include "MemSdCard.h"

using namespace mishmesh;

uint8_t simPins[16] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
static uint32_t s_now = 0;
uint32_t millis() { return s_now; }
uint32_t micros() { return s_now * 1000; }

ColorVal UIColor::window_bkg = 0, UIColor::title_bkg = 0, UIColor::title_txt = 1, UIColor::primary_txt = 1,
         UIColor::secondary_txt = 1, UIColor::warning_txt = 1, UIColor::popup_bkg = 0, UIColor::popup_txt = 1,
         UIColor::corp_blue = 1;

static sim::App s_app;
static sim::Contacts s_contacts;
static sim::Messages s_messages;
static sim::Storage s_storage;
static sim::Tone s_tone;
static sound::SoundEngine s_sound;
static UiShell* s_shell = nullptr;
static ShellSettings s_settings;
static SettingsCommand s_command;

#ifdef MISHMESH_TOUCH_UI
extern "C" uint8_t* lvPortWebPixels();
void lvPortWebTouch(bool down, int x, int y);
static touch::TouchShell s_touch;
static MemCard s_card;
static sim::Air s_air;
static WifiService s_wifi;
static lgfx::LGFX_Device s_dev(320, 240);

struct Panel : DisplayDriver {
  int pw = 320, ph = 240;
  bool on = true;
  Panel() : DisplayDriver(320, 240) {}
  bool isOn() override { return on; }
  void turnOn() override { on = true; }
  void turnOff() override { on = false; }
  void clear() override {}
  void startFrame(ColorVal) override {}
  void setTextSize(int) override {}
  void setColor(ColorVal) override {}
  void setCursor(int, int) override {}
  void print(const char*) override {}
  void fillRect(int, int, int, int) override {}
  void drawRect(int, int, int, int) override {}
  void drawXbm(int, int, const uint8_t*, int, int) override {}
  uint16_t getTextWidth(const char*) override { return 0; }
  void endFrame() override {}
};
#else
static MonoShell s_mono;

// One byte per pixel: 1 is ink on e-ink and light on OLED.
struct Panel : DisplayDriver {
  int pw, ph, scale = 1;
  bool on = true, eink = false;
  ColorVal cur = 1;
  std::vector<uint8_t> back, front;
  Panel(int w, int h, bool e) : DisplayDriver(w, h), pw(w), ph(h), eink(e), back(w * h), front(w * h) {}
  bool isOn() override { return on; }
  bool isEink() override { return eink; }
  bool hasLightBackground() const override { return eink; }
  bool supportsUiScale() const override { return eink; }
  void setUiScale(int m) override { scale = m; setLogicalSize(pw / m, ph / m); }
  void turnOn() override { on = true; }
  void turnOff() override { on = false; }
  void clear() override { std::fill(back.begin(), back.end(), 0); }
  void startFrame(ColorVal bkg) override { std::fill(back.begin(), back.end(), (uint8_t)bkg); }
  void setTextSize(int) override {}
  void setColor(ColorVal c) override { cur = c; }
  void setCursor(int, int) override {}
  void print(const char*) override {}
  uint16_t getTextWidth(const char* s) override { return (uint16_t)(6 * strlen(s)); }
  void fillRect(int x, int y, int w, int h) override {
    int x1 = min((x + w) * scale, pw), y1 = min((y + h) * scale, ph);
    for (int j = max(y * scale, 0); j < y1; j++)
      for (int i = max(x * scale, 0); i < x1; i++) back[j * pw + i] = (uint8_t)cur;
  }
  void drawRect(int x, int y, int w, int h) override {
    fillRect(x, y, w, 1);
    fillRect(x, y + h - 1, w, 1);
    fillRect(x, y, 1, h);
    fillRect(x + w - 1, y, 1, h);
  }
  void drawXbm(int x, int y, const uint8_t* bits, int w, int h) override {
    int stride = (w + 7) / 8;
    for (int j = 0; j < h; j++)
      for (int i = 0; i < w; i++)
        if (bits[j * stride + i / 8] & (0x80 >> (i & 7))) fillRect(x + i, y + j, 1, 1);
  }
  void endFrame() override { front = back; }
};
#endif
static Panel* s_panel = nullptr;

static void say(uint8_t from, uint32_t ago, const char* text) {
  uint32_t t = sim::epoch() - ago;
  uint8_t path[1] = {0xA4};
  s_messages.store.appendInbound(sim::dmKey(from), text, (uint16_t)strlen(text), t, t, 38, path, 1);
}
static void said(uint8_t to, uint32_t ago, const char* text) {
  uint32_t t = sim::epoch() - ago, ack = s_messages.nextAck++;
  s_messages.store.appendOutboundDM(sim::dmKey(to), text, (uint16_t)strlen(text), t, t, ack, 0);
  s_messages.store.markDelivered(ack, 1100);
}
static void chatter(uint8_t ch, uint32_t ago, const char* text) {
  uint32_t t = sim::epoch() - ago;
  uint8_t path[2] = {0x07, 0xA4};
  s_messages.store.appendInbound(channelKey(ch), text, (uint16_t)strlen(text), t, t, 22, path, 2);
}

extern "C" {

// eink picks the 250x122 panel for the button UI.
EMSCRIPTEN_KEEPALIVE int sim_begin(int self, int eink, int tzMinutes, double nowMs) {
  s_now = (uint32_t)nowMs;
  bool biscuit = self == 0xB1;
  uint8_t other = biscuit ? 0xF1 : 0xB1;
  s_app.name = biscuit ? "Biscuit" : "Pickle";
  s_app.tz = (int16_t)tzMinutes;
  s_app.eink = eink != 0;
  s_app.snd = &s_sound;
  s_app.seedAirtime();
  s_contacts.seed((uint8_t)self);
  s_messages.contacts = &s_contacts;

  s_messages.store.ensureChannel(0);
  chatter(0, 9400, "Gus: is this thing on");
  chatter(0, 9300, "Cpt. Toast: no");
  chatter(1, 5200, "Nonna: someone took my ladder");
  chatter(1, 5100, "Gus: it was the goats");
  chatter(1, 4300, "Nonna: the goats brought it back");
  say(0x90, 7200, "Soup is at 7. Bring a bowl and a radio.");
  said(0x90, 7100, "On my way!");
  say(other, 3000, biscuit ? "I can see your hill from here" : "Can you see my hill?");
  said(other, 2900, biscuit ? "I am waving" : "Yes. Are you waving?");
  for (int i = 0; i < s_messages.convoCount(); i++) {
    ConvoView v;
    if (s_messages.getConvo(i, v)) { s_messages.setActiveConvo(v.key); s_messages.clearActiveConvo(); }
  }

  s_sound.begin(&s_tone);
  s_sound.setVolume(sound::VolumeLevel::Mid);
  s_sound.setCategoryMask(0xFF);
  sound::setActiveEngine(&s_sound);
  quickReplyStore().begin(&s_storage);
  quickReplyStore().add("On my way");
  quickReplyStore().add("Beep boop");
  quickReplyStore().add("Bring snacks");
  quickReplyStore().add("Who is this?");
  uiPrefs().begin(&s_storage, !eink);
  clockService().begin(&s_storage);
  clockService().addCity(1);
  clockService().addCity(50);
  clockService().addCity(35);

  AppletContext ctx;
  ctx.app = &s_app;
  ctx.contacts = &s_contacts;
  ctx.messages = &s_messages;
  ctx.storage = &s_storage;
  ctx.sound = &s_sound;

#ifdef MISHMESH_TOUCH_UI
  s_wifi.begin(&s_air, &s_storage);
  s_app.net = &s_wifi;
  s_app.card = &s_card;
  s_panel = new Panel();
  uiPrefs().setLockScreen(false);
  uiPrefs().setTouchShortcut(2, 2);
  if (!s_touch.begin(&s_dev, s_panel, ctx, 0, 0, 5, false)) return 0;
  s_shell = &s_touch;
  s_settings.begin(&s_touch, s_panel, &s_card);
#else
  if (eink) uiPrefs().setUiScale(1);
  s_panel = new Panel(eink ? 250 : 128, eink ? 122 : 64, eink != 0);
  MonoShell::Settings ss = {0, 0, 0, 0, false};
  s_mono.begin(s_panel, ctx, ss, nullptr, nullptr);
  s_shell = &s_mono;
  s_settings.begin(&s_mono, s_panel);
#endif
  s_command.begin(ctx, &s_settings);
  return 1;
}

EMSCRIPTEN_KEEPALIVE void sim_loop(double nowMs) {
  s_now = (uint32_t)nowMs;
  s_contacts.tick();
#ifdef MISHMESH_TOUCH_UI
  s_wifi.loop(s_now);
#endif
  ClockEvent ev = clockService().tick(s_now, s_app.epochSeconds(), s_app.tzOffsetMinutes());
  if (ev != ClockEvent::None) s_shell->showClockAlert(ev);
  s_sound.tick(s_now);
  s_shell->loop(s_now);
}

// What the companion link's settings commands answer; "" when it is not one.
EMSCRIPTEN_KEEPALIVE const char* sim_command(const char* text) {
  static char reply[166];
  reply[0] = 0;
  s_command.run(text, reply, sizeof(reply));
  return reply;
}
EMSCRIPTEN_KEEPALIVE const char* sim_name() { return s_app.name.c_str(); }
EMSCRIPTEN_KEEPALIVE void sim_set_name(const char* name) {
  s_app.setNodeName(name);
  s_shell->requestRender();
#ifdef MISHMESH_TOUCH_UI
  // A radio shows its new name the next time it goes home. Here someone is watching.
  if (s_touch.atHome()) s_touch.goHome();
#endif
}
// kHz, Hz, SF, CR, dBm, repeating.
EMSCRIPTEN_KEEPALIVE int* sim_radio() {
  static int r[6];
  const RadioConfig& c = s_app.radio;
  r[0] = (int)(c.freqMhz * 1000 + 0.5f);
  r[1] = (int)(c.bwKhz * 1000 + 0.5f);
  r[2] = c.sf;
  r[3] = c.cr;
  r[4] = c.txPowerDbm;
  r[5] = c.repeater;
  return r;
}
EMSCRIPTEN_KEEPALIVE void sim_set_radio(int khz, int hz, int sf, int cr, int dbm, int repeat) {
  s_app.setRadioConfig({khz / 1000.0f, hz / 1000.0f, (uint8_t)sf, (uint8_t)cr, (int8_t)dbm, repeat != 0});
}

EMSCRIPTEN_KEEPALIVE uint8_t* sim_pixels() {
#ifdef MISHMESH_TOUCH_UI
  return lvPortWebPixels();
#else
  return s_panel->front.data();
#endif
}
EMSCRIPTEN_KEEPALIVE int sim_width() { return s_panel->pw; }
EMSCRIPTEN_KEEPALIVE int sim_height() { return s_panel->ph; }
EMSCRIPTEN_KEEPALIVE int sim_on() { return s_shell->isDisplayOn(); }
EMSCRIPTEN_KEEPALIVE void sim_wake() { s_shell->userWake(s_now); }
EMSCRIPTEN_KEEPALIVE void sim_pin(int pin, int down) { simPins[pin & 15] = down ? LOW : HIGH; }

EMSCRIPTEN_KEEPALIVE void sim_touch(int down, int x, int y) {
#ifdef MISHMESH_TOUCH_UI
  lvPortWebTouch(down != 0, x, y);
#endif
}

// channel < 0 is a direct message from that contact.
EMSCRIPTEN_KEEPALIVE void sim_receive(int from, int channel, const char* text, int hop) {
  uint32_t t = sim::epoch();
  uint8_t path[1] = {(uint8_t)hop};
  uint8_t hops = hop ? 1 : 0;
  ConvoKey k = channel < 0 ? sim::dmKey((uint8_t)from) : channelKey((uint8_t)channel);
  s_messages.store.appendInbound(k, text, (uint16_t)strlen(text), t, t, 34, path, hops);

  ConvoKey active;
  if (s_messages.store.activeConvo(active) && active.equals(k) && s_shell->isDisplayOn()) {
    s_shell->requestRender();
    return;
  }
  if (s_messages.notifyLevel(k) == NotifyLevel::Mute) return;
  s_messages.store.markNotifiable(k);
  sound::SoundId id;
  if (sound::resolveNotifyTone(s_messages.chatSound(k), s_app.notifyTone(channel >= 0),
                               sound::notifyTypeDefault(channel >= 0), id))
    s_sound.play(id);
  s_shell->showMessageAlert(k, msgAlertFor(s_shell->isDisplayOn(), true, s_shell->atHome()));
  s_shell->requestRender();
}

EMSCRIPTEN_KEEPALIVE void sim_ack(int ack, int tripMs) {
  s_messages.store.markDelivered((uint32_t)ack, (uint16_t)tripMs);
  s_shell->requestRender();
}

EMSCRIPTEN_KEEPALIVE void sim_home() {
  s_shell->userWake(s_now);
#ifdef MISHMESH_TOUCH_UI
  s_touch._drawer.closeNow();
  s_touch._appDrawer.closeNow();
  s_touch.goHome();
#else
  s_mono._host->popToRoot();
#endif
}

// Named by the label the button UI registers; the touch UI has the id.
EMSCRIPTEN_KEEPALIVE int sim_app(const char* label, int touchApp) {
  sim_home();
#ifdef MISHMESH_TOUCH_UI
  s_touch.openApp((touch::apps::App)touchApp);
  return 1;
#else
  for (const AppletRegistration* r = registeredApplets(); r; r = r->next)
    if (strcmp(r->label, label) == 0) { s_mono._host->push(r->applet); return 1; }
  return 0;
#endif
}

EMSCRIPTEN_KEEPALIVE void sim_chat(int with) {
  sim_home();
  ConvoKey k = sim::dmKey((uint8_t)with);
#ifdef MISHMESH_TOUCH_UI
  s_touch.jumpToChat(k);
#else
  messageThreadApplet().setTarget(k, s_messages.nameOf(k));
  s_mono._host->push(&messageThreadApplet());
#endif
}

EMSCRIPTEN_KEEPALIVE void sim_theme(int dark) {
#ifdef MISHMESH_TOUCH_UI
  uiPrefs().setDarkMode(dark != 0);
  s_touch.themeChanged();
#else
  uiPrefs().setDarkMode(dark != 0);
  s_shell->requestRender();
#endif
}

EMSCRIPTEN_KEEPALIVE void sim_wallpaper(int i) {
#ifdef MISHMESH_TOUCH_UI
  s_touch.setWallpaper((WallpaperChoice)i);
#endif
}

}  // extern "C"
