#include "UITask.h"
#include "../MyMesh.h"   // the_mesh, MyMesh::ui* hooks
#include "target.h"   // rtc_clock
#include <helpers/sensors/LocationProvider.h>
#include <mishmesh/Version.h>
#include <mishmesh/applets/settings/SetupDraft.h>   // shouldShowOnboarding
#include <mishmesh/applets/onboarding_logo.h>   // MeshCore + mishmesh wordmarks
#include <mishmesh/core/ClockService.h>
#include <mishmesh/core/QuickReplyStore.h>
#include <mishmesh/core/UiPrefs.h>
#include <mishmesh/core/TelemetryDecode.h>
#include <mishmesh/core/TimeFormat.h>
#include <mishmesh/core/Mention.h>
#include <mishmesh/core/MsgNotify.h>
#include <helpers/AdvertDataHelpers.h>   // ADV_TYPE_CHAT
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  #include <malloc.h>
#endif
#if defined(NRF52_PLATFORM)
  // Linker symbols bounding the heap. On the Adafruit nRF52 core new/malloc share
  // one newlib arena grown via _sbrk, so the real free RAM is the headroom above
  // the break plus freed chunks, i.e. total - currently-allocated. mallinfo()'s
  // fordblks alone misses the un-sbrk'd headroom and reads ~0.
  extern "C" {
    extern unsigned char __HeapBase[];
    extern unsigned char __HeapLimit[];
  }
#endif

// (ExtraFsMsgBackend replaces the old _msgIoBuf snapshot approach)

#ifdef MISHMESH_TX_PA_OUT_DDBM
static const int16_t TX_PA_OUT_DDBM[] = MISHMESH_TX_PA_OUT_DDBM;
static const mishmesh::TxPaTable TX_PA_TABLE = {
  MISHMESH_TX_PA_FIRST_SETTING,
  (uint8_t)(sizeof(TX_PA_OUT_DDBM) / sizeof(TX_PA_OUT_DDBM[0])),
  TX_PA_OUT_DDBM,
};
const mishmesh::TxPaTable* UITask::txPaTable() const { return &TX_PA_TABLE; }
#else
const mishmesh::TxPaTable* UITask::txPaTable() const { return nullptr; }
#endif

// On-flash record sizes of DataStore::saveContacts / saveChannels.
static const uint32_t CONTACT_REC_BYTES = 152;
static const uint32_t CHANNEL_REC_BYTES = 68;

// Size of a file on the filesystem the message logs live on, 0 if absent.
static uint32_t sharedFileSize(DataStore* ds, const char* path) {
  File f = ds->openRead(ds->extraFs(), path);
  if (!f) return 0;
  uint32_t n = f.size();
  f.close();
  return n;
}


#ifdef MISHMESH_WAKE_BTN
// The Wake button sits on an I2C expander, so it is sampled here at a gentle
// rate instead of being handed to a GPIO MomentaryButton.
void UITask::pollWakeButton() {
  static const uint32_t WAKE_POLL_MS = 20;
  uint32_t now = millis();
  if (now - _wakePolledAt < WAKE_POLL_MS) return;
  _wakePolledAt = now;
  bool down = board.readWakeButton();
  if (down && !_wakeWasDown) {
    if (_shell->isDisplayOn()) _shell->requestSleep();
    else _shell->userWake(now);
  }
  _wakeWasDown = down;
}
#endif

static void contactsSaveHook(void* ctx) { ((UITask*)ctx)->makeRoomForContacts(); }

// Free and total heap in bytes, best-effort per platform; 0 where unavailable.
static void platformHeap(uint32_t& freeBytes, uint32_t& totalBytes) {
#if defined(ESP32)
  freeBytes  = ESP.getFreeHeap();
  totalBytes = ESP.getHeapSize();
#elif defined(RP2040_PLATFORM)
  freeBytes  = rp2040.getFreeHeap();
  totalBytes = rp2040.getTotalHeap();
#elif defined(NRF52_PLATFORM)
  struct mallinfo mi = mallinfo();
  totalBytes = (uint32_t)(__HeapLimit - __HeapBase);
  uint32_t used = (uint32_t)mi.uordblks;
  freeBytes = used <= totalBytes ? totalBytes - used : 0;
#elif defined(STM32_PLATFORM)
  struct mallinfo mi = mallinfo();
  freeBytes  = (uint32_t)mi.fordblks;   // best-effort; total unknown
  totalBytes = 0;
#else
  freeBytes  = 0;
  totalBytes = 0;
#endif
}

static uint8_t brightnessValue(uint8_t idx) {
  // Low / Medium / High. This panel's visible range is top-weighted - low
  // contrast values all look similarly dim - so Medium sits well up the range
  // to read as distinct from Low. Floor of 1 is the dimmest the SH1106 contrast
  // register goes while the panel is still lit.
  static const uint8_t LEVELS[] = { 1, 96, 255 };
  return LEVELS[idx < 3 ? idx : 2];
}

uint32_t UITask::epochSeconds() const {
  return rtc_clock.getCurrentTime();
}

void UITask::setScreenBrightnessIndex(uint8_t idx) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  if (idx > 2) idx = 2;
  p->screen_brightness = idx + 1;   // stored index+1; 0 stays reserved for "unset"
  the_mesh.savePrefs();
  if (_display) _display->setBrightness(brightnessValue(idx));
}

void UITask::previewScreenBrightnessIndex(uint8_t idx) {
  if (_display) _display->setBrightness(brightnessValue(idx));
}

void UITask::setAutoTimeSync(bool on) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (p) { p->manual_time_set = on ? 0 : 1; the_mesh.savePrefs(); }
  applyTimeSyncGate(on);
  // Turning auto back on: request a prompt re-sync so the clock corrects on the
  // next GPS fix instead of waiting out the ~30-min interval. Suppression-only:
  // this arms a pending sync; it does not power GPS on, so it's a no-op when GPS
  // is disabled or has no fix.
  if (on && _sensors) {
    LocationProvider* lp = _sensors->getLocationProvider();
    if (lp) lp->syncTime();
  }
}

void UITask::setEpochSeconds(uint32_t secs) {
  rtc_clock.setCurrentTime(secs);
}

const char* UITask::rtcChip() const { return rtc_clock.chipName(); }

void UITask::applyTimeSyncGate(bool on) {
  if (!_sensors) return;
  LocationProvider* lp = _sensors->getLocationProvider();
  if (lp) lp->setTimeSyncEnabled(on);
}

bool UITask::systemStats(mishmesh::SystemStats& out) const {
  uint32_t freeHeap = 0, totalHeap = 0;
  platformHeap(freeHeap, totalHeap);
  if (freeHeap && (_heap_min == 0 || freeHeap < _heap_min)) _heap_min = freeHeap;

  out.heapFreeBytes    = freeHeap;
  out.heapMinFreeBytes = _heap_min;
  out.heapTotalBytes   = totalHeap;
  out.contactsUsed     = (uint16_t)the_mesh.getNumContacts();
  out.contactsMax      = (uint16_t)MAX_CONTACTS;
  out.storageUsedKb    = the_mesh.getStorageUsedKb();
  out.storageTotalKb   = the_mesh.getStorageTotalKb();
  out.uptimeSecs       = millis() / 1000;
  out.batteryMv        = batteryMillivolts();
  float mcu_temp = _board->getMCUTemperature();   // NAN on MCUs without a die sensor
  if (!isnan(mcu_temp)) out.mcuTempC10 = (int16_t)lroundf(mcu_temp * 10.0f);
#ifdef FIRMWARE_VERSION
  out.meshcoreVersion  = FIRMWARE_VERSION;
#else
  out.meshcoreVersion  = nullptr;
#endif
  out.mishmeshVersion  = MISHMESH_VERSION;
  return true;
}

bool UITask::airtimeStats(mishmesh::AirtimeStats& out) const {
  out.txTotalMs  = the_mesh.getTotalAirTime();
  out.rxTotalMs  = the_mesh.getReceiveAirTime();
  out.txBudgetMs = the_mesh.getRemainingTxBudget();
  // Budget capacity mirrors Dispatcher's math: window * 1/(1 + airtime_factor).
  // getDutyCycleWindowMs()/getAirtimeBudgetFactor() aren't public, so recompute
  // from the same inputs - the window is the Dispatcher default (1h), and the
  // factor is the persisted NodePrefs value MyMesh feeds back to the Dispatcher.
  const uint32_t windowMs = 3600000u;
  float factor = _node_prefs ? _node_prefs->airtime_factor : 1.0f;
  if (factor < 0.0f) factor = 0.0f;
  out.windowMs    = windowMs;
  out.txBudgetMax = (uint32_t)(windowMs / (1.0f + factor));
  out.sentFlood   = the_mesh.getNumSentFlood();
  out.sentDirect  = the_mesh.getNumSentDirect();
  out.recvFlood   = the_mesh.getNumRecvFlood();
  out.recvDirect  = the_mesh.getNumRecvDirect();
  out.history     = &_airtime;
  return true;
}

uint16_t UITask::batteryMillivolts() const {
  uint32_t now = millis();
  if (_batt_mv == 0 || now - _batt_sampled_at >= 8000) {
    uint16_t mv = getBattMilliVolts();
    _batt_mv = _batt_mv ? (uint16_t)((_batt_mv * 3 + mv) / 4) : mv;
    _batt_sampled_at = now;
  }
  return _batt_mv;
}

void UITask::busyTick(void* self) {
  ((UITask*)self)->_sound.tick(millis());
}

void UITask::drawBootSplash(DisplayDriver* disp) {
  using namespace mishmesh;
  const int gap = 5;   // matches the onboarding Welcome stacking
  const int blockH = MESHCORE_LOGO_H + gap + MISHMESH_LOGO_H;
  const int top = (disp->height() - blockH) / 2;
  disp->drawXbm((disp->width() - MESHCORE_LOGO_W) / 2, top,
                MESHCORE_LOGO, MESHCORE_LOGO_W, MESHCORE_LOGO_H);
  const int left = (disp->width() - MISHMESH_LOGO_W) / 2;
  const int y = top + MESHCORE_LOGO_H + gap;
#ifdef MISHMESH_TOUCH_UI
  // RGB565 of the wordmark's inks, one a letter; a blank column ends each letter.
  static const ColorVal BLUE = 0x5B9F, RED = 0xFA46, YELLOW = 0xFE41;
  static const ColorVal INKS[] = {BLUE, RED, YELLOW, BLUE, RED, BLUE, YELLOW, RED};
  int letter = 0;
  for (int c = 0; c < MISHMESH_LOGO_W; c++) {
    bool blank = true;
    disp->setColor(INKS[letter]);
    for (int r = 0; r < MISHMESH_LOGO_H; r++) {
      if (!(MISHMESH_LOGO[r * ((MISHMESH_LOGO_W + 7) / 8) + c / 8] & (0x80 >> (c % 8)))) continue;
      disp->fillRect(left + c, y + r, 1, 1);
      blank = false;
    }
    if (blank) letter++;
  }
#else
  disp->drawXbm(left, y, MISHMESH_LOGO, MISHMESH_LOGO_W, MISHMESH_LOGO_H);
#endif
}

void UITask::factoryReset(bool keepIdentity) { the_mesh.uiFactoryReset(keepIdentity); }

void UITask::selfPublicKeyHex(char* out, size_t cap, int bytes) const {
  if (!out || !cap) return;
  if (bytes < 1) bytes = 1;
  if ((size_t)(2 * bytes + 1) > cap) bytes = (int)((cap - 1) / 2);
  mesh::Utils::toHex(out, the_mesh.self_id.pub_key, bytes);
}

void UITask::markOnboardingComplete() {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (p) { p->onboarding_state = 2; the_mesh.savePrefs(); }
}

void UITask::resetOnboarding() {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (p) { p->onboarding_state = 1; the_mesh.savePrefs(); }   // IN_PROGRESS: gate re-shows the wizard
  _board->reboot();   // does not return
}

#ifdef MISHMESH_TOUCH_UI
uint8_t UITask::wallpaperIndex() const {
  const NodePrefs* p = the_mesh.getNodePrefs();
  return p ? p->wallpaper : 0;
}

void UITask::setWallpaperIndex(uint8_t i) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p || p->wallpaper == i) return;
  p->wallpaper = i;
  the_mesh.savePrefs();
}
#endif

uint32_t UITask::blePin() const { return the_mesh.getBLEPin(); }

void UITask::setBleEnabled(bool on) {
  if (on) enableBluetooth(); else disableBluetooth();
  // Persist so the choice survives reboot; startInterface() re-enables the
  // link on every boot, so UITask::begin() re-applies this on startup.
  if (_node_prefs) { _node_prefs->ble_enabled = on ? 1 : 0; the_mesh.savePrefs(); }
}

bool UITask::sendAdvert(bool flood) { return the_mesh.sendSelfAdvert(flood); }

bool UITask::shareLocationInAdvert() const {
  NodePrefs* p = the_mesh.getNodePrefs();
  return p && p->advert_loc_policy == ADVERT_LOC_SHARE;
}

void UITask::setShareLocationInAdvert(bool on) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->advert_loc_policy = on ? ADVERT_LOC_SHARE : ADVERT_LOC_NONE;
  the_mesh.savePrefs();
}

uint8_t UITask::pathHashMode() const {
  NodePrefs* p = the_mesh.getNodePrefs();
  return p ? p->path_hash_mode : 0;
}

void UITask::setPathHashMode(uint8_t mode) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p || mode > 2) return;               // mode 3 reserved
  p->path_hash_mode = mode;
  the_mesh.savePrefs();
}

void UITask::setSoundVolume(uint8_t level) {
  _sound.setVolume((mishmesh::sound::VolumeLevel)level);
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->sound_volume = level;
  the_mesh.savePrefs();
}

void UITask::setNotifyTone(bool channel, uint8_t encoded) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  if (channel) p->notify_tone_ch = encoded; else p->notify_tone_dm = encoded;
  the_mesh.savePrefs();
}

int8_t UITask::txPowerMax() const { return the_mesh.uiTxPowerMax(); }

void UITask::setRadioConfig(const mishmesh::RadioConfig& c) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->freq = c.freqMhz; p->bw = c.bwKhz; p->sf = c.sf; p->cr = c.cr;
  p->tx_power_dbm = c.txPowerDbm;
  // Off-grid repeat only where the frequency is a permitted repeat band.
  bool allowRepeat = c.repeater &&
      the_mesh.uiIsValidRepeatFreq((uint32_t)(c.freqMhz * 1000.0f + 0.5f));
  p->setRepeatEn(allowRepeat);
  the_mesh.savePrefs();
  the_mesh.uiApplyRadioParams();   // live, no reboot
}

void UITask::setSavedRepeatFreq(float f) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->repeat_saved_freq = f;
  the_mesh.savePrefs();
}

int UITask::repeatFreqCount() const { return the_mesh.uiRepeatFreqCount(); }

float UITask::repeatFreqMhz(int i) const {
  return (float)the_mesh.uiRepeatFreqKhz(i) / 1000.0f;
}

void UITask::setTzOffsetMinutes(int16_t m) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  if (m < -720) m = -720; else if (m > 840) m = 840;
  p->tz_quarter_hours = (int8_t)(m / 15);
  p->tz_city_index = -1;         // raw offset = custom
  _tzCacheMin = 0xFFFFFFFFu;     // invalidate memo
  the_mesh.savePrefs();
}

void UITask::setTzCity(int cityIndex) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  if (cityIndex < 0 || cityIndex >= mishmesh::worldCityCount()) return;   // reject garbage
  p->tz_city_index = (int8_t)cityIndex;
  int16_t off = mishmesh::worldCityOffsetNow(cityIndex, epochSeconds());
  if (off < -720) off = -720; else if (off > 840) off = 840;
  p->tz_quarter_hours = (int8_t)(off / 15);   // keep the fixed-offset fallback in sync
  _tzCacheMin = 0xFFFFFFFFu;
  the_mesh.savePrefs();
}

void UITask::setTimeFormat12h(bool on) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->time_fmt_12h = on ? 1 : 0;
  the_mesh.savePrefs();
}

void UITask::setDateFormat(uint8_t f) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->date_format = f < (uint8_t)mishmesh::DateFormat::COUNT ? f : 0;
  the_mesh.savePrefs();
}

void UITask::setScreenSleepIndex(uint8_t idx) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->screen_sleep = mishmesh::screenSleepIndexToStored(idx);
  the_mesh.savePrefs();
  if (_shell) _shell->setAutoOffMillis(mishmesh::screenSleepMillis(idx));   // live
}

void UITask::setSleepScreenIndex(uint8_t idx) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->sleep_screen = idx < mishmesh::SLEEP_SCREEN_COUNT ? idx : 0;
  the_mesh.savePrefs();
  if (_shell) _shell->setSleepScreen(p->sleep_screen);   // live
}

void UITask::setSleepOrientation(uint8_t idx) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->sleep_rotation = idx < mishmesh::SLEEP_ORIENT_COUNT ? idx : 0;
  the_mesh.savePrefs();
  if (_shell) _shell->setSleepOrientation(p->sleep_rotation);   // live
}

void UITask::setWakeHomeIndex(uint8_t idx) {
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return;
  p->wake_home = mishmesh::wakeHomeIndexToStored(idx);
  the_mesh.savePrefs();
  if (_shell) _shell->setWakeHomeMillis(mishmesh::wakeHomeMillis(idx));   // live
}

bool UITask::setNodeName(const char* name) {
  if (!mishmesh::isValidNodeName(name)) return false;
  NodePrefs* p = the_mesh.getNodePrefs();
  if (!p) return false;
  size_t n = strlen(name);
  if (n > sizeof(p->node_name) - 1) n = sizeof(p->node_name) - 1;
  memcpy(p->node_name, name, n);
  p->node_name[n] = 0;
  the_mesh.savePrefs();
  return true;
}

void UITask::setGpsEnabled(bool on) {
  if (!_sensors) return;
  _sensors->setSettingValue("gps", on ? "1" : "0");
  NodePrefs* p = the_mesh.getNodePrefs();     // persist like ui-tiny does
  if (p) { p->gps_enabled = on ? 1 : 0; the_mesh.savePrefs(); }
}

void UITask::begin(DisplayDriver* display, SensorManager* sensors, NodePrefs* node_prefs,
                   MultiSerialInterface* interfaceManager, BaseChatMesh*, uint32_t,
                   const char*, const char*) {
  _interfaceManager = interfaceManager;
  _display = display;
  _sensors = sensors;
  _node_prefs = node_prefs;
  // apply the persisted auto/manual time-sync state to the GPS provider
  applyTimeSyncGate(_node_prefs ? _node_prefs->manual_time_set == 0 : true);
  // Re-apply the persisted BLE/serial toggle: startInterface() unconditionally
  // enable()s the link on every boot, so honor a stored "off" here.
  if (_node_prefs && _node_prefs->ble_enabled == 0) disableBluetooth();

  if (_display == nullptr) return;   // headless build

  // wire the flash backend and load persisted index/history.
  {
    DataStore* ds = the_mesh.getStore();
    if (ds && ds->extraFs()) {
      _backend.begin(*ds->extraFs());
      // Contacts, channels, the advert blobs and the /mm prefs live on this
      // filesystem too. Without QSPI flash all of it is 100 KB, so the store is
      // told what to leave them; the blob file is the one rewritten in place.
      mishmesh::SharedFsUse use;
      use.blockSize        = _backend.blockSize();
      use.channelsBytes    = sharedFileSize(ds, "/channels2");
#ifdef MAX_GROUP_CHANNELS
      use.channelsMaxBytes = MAX_GROUP_CHANNELS * CHANNEL_REC_BYTES;
#else
      use.channelsMaxBytes = 0;
#endif
      use.rewriteBytes     = sharedFileSize(ds, "/adv_blobs");
      _msgStore.setSpacePolicy(mishmesh::msgSpacePolicy(use));
      the_mesh.uiSetContactsSaveHook(contactsSaveHook, this);
    }
  }
  _msgStore.begin(&_backend);
  // A DM left pending by the previous session can never be ACK-matched (the ack
  // tables are RAM-only), so it reads as failed from here on instead of showing
  // "sending" forever. No flash work: boot must not scale with the backlog.
  _msgStore.failStalePendingDMs();
  _msgSvc.store = &_msgStore;
  _msgSvc.retry = &_retry;            // expose live retry counts to the thread view
  _retryGlue.store = &_msgStore;      // auto-retry acts on the same store
  _theStorage.ds = the_mesh.getStore();
  _msgSvc.storage = &_theStorage;     // per-chat region persistence
  if (_display && _display->supportsBrightness())
    _display->setBrightness(brightnessValue(screenBrightnessIndex()));   // apply persisted level on boot
  the_mesh.uiSetMessageStore(&_msgStore);
  // Surface joined channels (e.g. the default Public channel) as chats even
  // before any message arrives - the store is otherwise only fed on message capture.
  the_mesh.uiSeedChannels();
  // Drop phantom channel chats left by the null/zero-key channel bug: a channel
  // convo whose slot is cleared (all-zero secret) isn't a real chat. Collect
  // first, then delete (deleteConvo reorders the list). Persists via loop's seq
  // save. The core fix (the zero-secret skip in BaseChatMesh) prevents new ones
  // from being created.
  {
    mishmesh::ConvoKey drop[mishmesh::MAX_CONVOS];
    int nDrop = 0;
    for (int i = 0; i < _msgStore.convoCount() && nDrop < (int)mishmesh::MAX_CONVOS; i++) {
      mishmesh::ConvoSummary cs;
      if (!_msgStore.getConvo(i, cs) || cs.key.type != 1) continue;
      ChannelDetails cd;
      bool phantom = !the_mesh.getChannel(cs.key.id[0], cd);
      if (!phantom) {
        phantom = true;
        for (size_t b = 0; b < sizeof(cd.channel.secret); b++)
          if (cd.channel.secret[b]) { phantom = false; break; }
      }
      if (phantom) drop[nDrop++] = cs.key;
    }
    for (int i = 0; i < nDrop; i++) _msgStore.deleteConvo(drop[i]);
  }

  // bring up the sound subsystem and restore persisted prefs.
  _sound.begin(mishmesh::sound::defaultToneOutput());
  _sound.setVolume((mishmesh::sound::VolumeLevel)_node_prefs->sound_volume);
  _sound.setCategoryMask(_node_prefs->sound_mute_mask);
  // Master mute is intentionally NOT restored from the legacy buzzer_quiet pref:
  // mishmesh has no on-device mute toggle yet, so honoring a stale muted flag left by a
  // previously-flashed firmware would strand the device silent with no way to unmute.
  // Default audible; a future mishmesh sound-settings screen will own master mute.
#ifdef MISHMESH_SILENT
  _sound.setMasterMute(true);
#else
  _sound.setMasterMute(false);
#endif
  mishmesh::sound::setActiveEngine(&_sound);

  mishmesh::AppletContext ctx;
  ctx.app = this;
  ctx.contacts = this;
  ctx.messages = &_msgSvc;
  _theStorage.ds = the_mesh.getStore();
  ctx.storage = &_theStorage;
  mishmesh::quickReplyStore().begin(&_theStorage);   // load canned replies
  mishmesh::uiPrefs().begin(&_theStorage,   // battery style + home shortcuts
                            !(_display && _display->isEink()));
  mishmeshBatteryCalFactor = mishmesh::uiPrefs().battCalPercent() / 100.0f;   // apply persisted trim
  // Magnification changes what width()/height() report, so it has to be settled
  // before the host builds its canvas around them.
  if (_display && _display->supportsUiScale())
    _display->setUiScale(mishmesh::uiPrefs().uiScale());
  if (_display && _display->supportsOrientation())
    _display->setDisplayRotation(mishmesh::uiPrefs().rotation());
  mishmesh::clockService().begin(&_theStorage);   // alarm / world cities / timer duration
  ctx.sound = &_sound;
#ifdef MISHMESH_WIFI
  _wifiDriver.setHostname(nodeName());
  _wifi.begin(&_wifiDriver, &_theStorage);
#endif
#ifdef MISHMESH_SD_MMC
  _sd.begin(MISHMESH_SD_CLK, MISHMESH_SD_CMD, MISHMESH_SD_D0, [] { return board.sdCardInserted(); });
#endif
  // first-boot onboarding gate
  uint8_t obState = _node_prefs ? _node_prefs->onboarding_state : 2;
  bool onboarding = mishmesh::shouldShowOnboarding(obState, the_mesh.identityFresh());
  if (onboarding && obState == 0 && _node_prefs) {   // first show: mark in-progress (resumable)
    _node_prefs->onboarding_state = 1; the_mesh.savePrefs();
  }
#ifdef MISHMESH_TOUCH_UI
  // Without a shell the radio keeps running; the panel just stays on the splash.
  if (_touchShell.begin(::display.lgfxDevice(), _display, ctx,
                        mishmesh::screenSleepMillis(screenSleepIndex()),
                        mishmesh::wakeHomeMillis(wakeHomeIndex()), MISHMESH_BACK_BTN_PIN, onboarding)) {
    _shell = &_touchShell;
    _shellSettings.begin(&_touchShell, _display, sdCard());
    _settingsCommand.begin(ctx, &_shellSettings);
  } else
    Serial.println("touch UI: out of memory for LVGL buffers");
#else
  MonoShell::Settings ss;
  ss.autoOffMs = mishmesh::screenSleepMillis(screenSleepIndex());   // honor saved sleep pref
  ss.wakeHomeMs = mishmesh::wakeHomeMillis(wakeHomeIndex());
  ss.sleepScreen = sleepScreenIndex();
  ss.sleepOrientation = sleepOrientation();
  ss.onboarding = onboarding;
  _monoShell.begin(_display, ctx, ss, &UITask::busyTick, this);
  _shell = &_monoShell;
  _shellSettings.begin(&_monoShell, _display);
  _settingsCommand.begin(ctx, &_shellSettings);
#endif
#ifdef MISHMESH_BLE_KEYBOARD
  _btKeyboard.begin();
  _monoShell.host()->addSource(&_btKeys);
#endif
  _sound.play(mishmesh::sound::SoundId::BootJingle);
}

// Both message callbacks fire inside a mesh recv callback, just before MyMesh
// appends the message to the store. Schedule the index flush and leave the
// repaint to the next UITask::loop(); don't drive the render pipeline here.
void UITask::onMessageRecv(mesh::Packet* /*pkt*/, const ContactInfo& from, uint8_t txt_type,
                           uint32_t /*sender_timestamp*/, const char* text) {
  // Admin CLI replies come through here too. Latch every one, asked for or not:
  // the phone app may have sent the command, and a waiting panel sorts it out by
  // sender. TXT_TYPE_CLI_COMMAND is someone commanding us, not a reply.
  if (txt_type == TXT_TYPE_CLI_DATA) { _cliReplies.latch(from.id.pub_key, text); return; }
  if (!(txt_type == TXT_TYPE_PLAIN || txt_type == TXT_TYPE_SIGNED_PLAIN)) return;
  _msgFlushAt = millis() + 8000;
  if (!hasConnection()) notify(UIEventType::contactMessage);
}

void UITask::onChannelMessageRecv(mesh::Packet* /*pkt*/, ChannelDetails& /*channel_details*/,
                                  const char* /*text*/) {
  if (!hasConnection()) notify(UIEventType::channelMessage);
  _msgFlushAt = millis() + 8000;
}

void UITask::onQueueSizeChanged(int /*msgcount*/) {
}

void UITask::notify(UIEventType t) {
  // Runs inside a mesh recv callback, BEFORE MyMesh appends the message
  // to the store. Delivery acks have no store dependency, so chirp now; message
  // notifications are deferred to loop() so the router sees the fresh store.
  using namespace mishmesh::sound;
  if (t == UIEventType::ack) {
    _sound.play(SoundId::MsgAck);
    if (_shell) _shell->requestRender();
    return;
  }
  if (t == UIEventType::contactMessage || t == UIEventType::channelMessage) {
    _notifyPending = true;
    _notifyEvent = t;
  }
}

// Per-chat override wins (On/Off); Default follows the global toggle.
bool UITask::wakeAllowedFor(const mishmesh::ConvoKey& c) const {
  switch (_msgSvc.chatWake(c)) {
    case mishmesh::WakeOverride::On:  return true;
    case mishmesh::WakeOverride::Off: return false;
    default:                          return _msgSvc.getMessagesConfig().wakeOnMessage;
  }
}

void UITask::dispatchNotification(UIEventType t) {
  // The notification router. Picks the least-intrusive visual level for
  // an incoming message based on what the user is doing, and gates the alert sound
  // the same way (silent while the relevant chat is open). Called from loop(), so
  // the store already reflects the just-arrived message.
  using namespace mishmesh::sound;

  bool inbound = (t == UIEventType::contactMessage || t == UIEventType::channelMessage);
  if (!inbound) return;
  bool isChannel = (t == UIEventType::channelMessage);

  mishmesh::ConvoKey c;
  if (!_msgStore.lastInbound(c)) {                 // shouldn't happen post-capture
    _sound.play(mishmesh::sound::notifyTypeDefault(isChannel));
    if (_shell) _shell->requestRender();
    return;
  }

  mishmesh::ConvoKey active;
  bool inThisChat = _msgStore.activeConvo(active) && active.equals(c);
  bool sleeping   = _shell && !_shell->isDisplayOn();

  // Reading this very chat (awake): the thread surfaces the arrival itself.
  if (inThisChat && !sleeping) {
    if (_shell) _shell->requestRender();
    return;
  }

  // Per-chat notification level gate. DMs only ever store All or Mute, so the
  // MentionsOnly branch is effectively channel-only.
  mishmesh::NotifyLevel lvl = _msgSvc.notifyLevel(c);
  bool mention = false;
  if (c.type == 1 && lvl == mishmesh::NotifyLevel::MentionsOnly) {
    int mc = _msgStore.messageCount(c);
    mishmesh::MsgRecord mr;
    if (mc > 0 && _msgStore.getMessage(c, mc - 1, mr) && mr.text) {
      char body[mishmesh::MAX_TEXT + 1];
      uint16_t bl = mr.textLen < mishmesh::MAX_TEXT ? mr.textLen : mishmesh::MAX_TEXT;
      memcpy(body, mr.text, bl); body[bl] = 0;
      mention = mishmesh::textMentions(body, nodeName());
    }
  }
  bool alerts = (lvl == mishmesh::NotifyLevel::All) ||
                (lvl == mishmesh::NotifyLevel::MentionsOnly && mention);

  if (!alerts) {
    // Mute, or a non-mention in a mentions-only chat: list badge already updated
    // at capture; stay silent and out of the global count.
    if (_shell) _shell->requestRender();
    return;
  }

  _msgStore.markNotifiable(c);   // feeds totalNotifyUnread() (global indicator/bubble)
  {
    uint8_t typeByte = isChannel ? _node_prefs->notify_tone_ch : _node_prefs->notify_tone_dm;
    SoundId id;
    if (mishmesh::sound::resolveNotifyTone(_msgSvc.chatSound(c), typeByte,
                                           mishmesh::sound::notifyTypeDefault(isChannel), id)) {
      _sound.play(id);            // false -> Silent: skip the beep, visual path continues
      _reminderKey = c;
      _reminder.noteArrival(millis());   // inside the if: a Silent chat never repeats
    }
  }
  if (!_shell) return;

  // A blocked chat leaves the panel dark: markNotifiable already updated the
  // unread count, so home shows it on the next manual wake. Raising the banner
  // under a dark screen would drop the user into an alert they never saw.
  mishmesh::MsgAlert how =
      mishmesh::msgAlertFor(!sleeping, sleeping && wakeAllowedFor(c), _shell->atHome());
  if (how != mishmesh::MsgAlert::None) _shell->showMessageAlert(c, how);
  _shell->requestRender();
}

void UITask::tickUnreadReminder() {
  // Repeat the alert tone while notifiable messages sit unread. Runs
  // with the screen off too - that is the point: the node lives in a pocket or a
  // backpack and has to draw attention to itself. Any key press since the arrival
  // counts as "seen" and stops it (see UnreadReminder).
  if (!_shell || millis() < _reminderCheckAt) return;
  _reminderCheckAt = millis() + 250;

  if (_sound.isPlaying()) return;

  mishmesh::MessagesConfig cfg = _msgSvc.getMessagesConfig();
  _reminder.configure((uint16_t)cfg.repeatMins * 60, (uint16_t)cfg.repeatStopMins * 60);
  if (!_reminder.tick(millis(), _msgSvc.totalNotifyUnread(), _shell->lastInputMs())) return;

  bool isChannel = _reminderKey.type == 1;
  uint8_t typeByte = isChannel ? _node_prefs->notify_tone_ch : _node_prefs->notify_tone_dm;
  mishmesh::sound::SoundId id;
  if (mishmesh::sound::resolveNotifyTone(_msgSvc.chatSound(_reminderKey), typeByte,
                                         mishmesh::sound::notifyTypeDefault(isChannel), id))
    _sound.play(id);
}

void UITask::loop() {
#ifdef MISHMESH_BLE_KEYBOARD
  _btKeyboard.loop(millis(), isBluetoothEnabled());
#endif
#ifdef MISHMESH_SD_MMC
  _sd.poll(millis());
#endif
#ifdef MISHMESH_WIFI
  _wifi.loop(millis());
  if (uint32_t t = _ntp.loop(_wifi.online() && autoTimeSync())) rtc_clock.setCurrentTime(t);
#endif
  // debounced message-store persistence. Each change pushes the quiet
  // window out, but _msgDirtySince caps total deferral so a continuously-active
  // convo can't starve the write forever (which would lose mark-as-read across a
  // restart). Flush on whichever fires first.
  static const uint32_t MSG_FLUSH_DEBOUNCE_MS = 8000;   // quiet period before writing
  static const uint32_t MSG_FLUSH_MAX_DEFER_MS = 15000;  // hard cap on deferral under load
  if (_msgStore.seq() != _msgDirtySeq) {
    _msgDirtySeq = _msgStore.seq();
    _msgFlushAt  = millis() + MSG_FLUSH_DEBOUNCE_MS;
    if (_msgDirtySince == 0) _msgDirtySince = millis();   // start the cap on first dirty
  }
  bool capHit = _msgDirtySince && (millis() - _msgDirtySince >= MSG_FLUSH_MAX_DEFER_MS);
  if ((_msgFlushAt && millis() >= _msgFlushAt) || capHit) {
    _msgFlushAt = 0; _msgDirtySince = 0;
    _msgStore.saveIndex();   // persist the in-RAM index to flash
  }
  // Drain a deferred message notification now that the store is up to date.
  if (_notifyPending) {
    _notifyPending = false;
    dispatchNotification(_notifyEvent);
  }

  // Auto-retry of undelivered direct messages: every ~6s, ask the store which of
  // the DMs the engine is watching are still pending, then let it re-transmit /
  // fail the due ones. Entries only ever enter the engine from the send path, so
  // nothing is retried across a reboot and a tracked message's attempt count is
  // never reset by whatever else the store holds. The scan runs a little under
  // RETRY_INTERVAL_MS so a due retry never waits a whole extra interval. Deferred
  // one interval so it never runs during the boot jingle (a long blocking scan
  // there would freeze the loop and leave the tone stuck on).
  static const uint32_t RETRY_SCAN_MS = 6000;
  if (_retryScanAt == 0) _retryScanAt = millis() + RETRY_SCAN_MS;
  if (millis() >= _retryScanAt) {
    _retryScanAt = millis() + RETRY_SCAN_MS;
    mishmesh::MessagesConfig mc = _msgSvc.getMessagesConfig();
    _retry.configure(mc.autoRetry, mc.autoResetPath);
    if (!mc.autoRetry) {
      _retry.reset();
    } else if (_retry.trackedCount() > 0) {   // nothing in flight = no flash walk
      uint32_t now = millis();
      mishmesh::ConvoKey pk[mishmesh::RetryEngine::MAX_PENDING];
      uint32_t pt[mishmesh::RetryEngine::MAX_PENDING];
      bool     pending[mishmesh::RetryEngine::MAX_PENDING];
      int pn = _retry.snapshot(pk, pt);
      _msgStore.checkPendingDMs(pk, pt, pending, pn);
      _retry.beginScan();
      for (int i = 0; i < pn; i++) if (pending[i]) _retry.see(pk[i], pt[i]);
      _retry.endScan(now, _retryGlue);
    }
  }
  if (_shell != nullptr) {
    // Clock engine: the stopwatch/timer/alarm keep counting while their UI is
    // closed; a fired timer/alarm raises the alert screen from any state.
    mishmesh::ClockEvent cev =
        mishmesh::clockService().tick(millis(), epochSeconds(), tzOffsetMinutes());
    if (cev != mishmesh::ClockEvent::None) {
      _shell->showClockAlert(cev);
    }
    // one-shot "contacts full" banner. getNumContacts() is an O(1)
    // counter read, so polling every loop is cheap. Fires on the not-full -> full
    // transition when auto-add can no longer make room (overwrite off) and the
    // user hasn't disabled the alert; the latch re-arms when the store drops.
    {
      mishmesh::AutoAddConfig aac = getAutoAdd();
      uint16_t used = (uint16_t)the_mesh.getNumContacts();
      if (_contactsFullLatch.update(used, (uint16_t)MAX_CONTACTS,
                                    aac.notifyWhenFull, aac.overwriteOldest)) {
        _shell->showContactsFull(used, (uint16_t)MAX_CONTACTS);
      }
    }
    _sound.tick(millis());
    tickUnreadReminder();
    // bank per-minute airtime deltas; cheap, advances buckets only on
    // minute rollover, and runs regardless of the active applet so the graph has
    // history even when it wasn't on screen.
    _airtime.tick(millis(), the_mesh.getTotalAirTime(), the_mesh.getReceiveAirTime());
#ifdef MISHMESH_WAKE_BTN
    pollWakeButton();
#endif
    _shell->loop(millis());
  }
}

// --- mishmesh::ContactsService -------------------------------------------------
// AUTO_ADD_* bitmask values come from NodePrefs.h (shared with MyMesh).

int UITask::countByKind(mishmesh::ContactKind k) const {
  int n = the_mesh.getNumContacts();
  int count = 0;
  for (int i = 0; i < n; i++) {
    const ContactInfo* c = the_mesh.getContactPtrByIdx(i);
    if (c && c->type == (uint8_t)k) count++;
  }
  return count;
}

void UITask::fillView(const ContactInfo& c, mishmesh::ContactView& out) {
  out.name = c.name;
  out.type = c.type;
  out.isFavourite = (c.flags & 0x01) != 0;
  out.hasPath = c.out_path_len != OUT_PATH_UNKNOWN;
  out.hops = out.hasPath ? (c.out_path_len & 63) : 0;
  out.lastAdvert = c.last_advert_timestamp;
  out.pubKey = c.id.pub_key;
  out.hasLocation = (c.gps_lat != 0 || c.gps_lon != 0);
  out.gpsLat = c.gps_lat;
  out.gpsLon = c.gps_lon;
  out.heardAt = c.lastmod;   // our-clock receive time, for the Recent tab
}

bool UITask::getByKind(mishmesh::ContactKind k, int index, mishmesh::ContactView& out) const {
  int n = the_mesh.getNumContacts();
  int seen = 0;
  for (int i = 0; i < n; i++) {
    const ContactInfo* c = the_mesh.getContactPtrByIdx(i);
    if (c && c->type == (uint8_t)k) {
      if (seen == index) { fillView(*c, out); return true; }
      seen++;
    }
  }
  return false;
}

int UITask::countFavourites() const {
  int n = the_mesh.getNumContacts();
  int count = 0;
  for (int i = 0; i < n; i++) {
    const ContactInfo* c = the_mesh.getContactPtrByIdx(i);
    if (c && (c->flags & 0x01)) count++;
  }
  return count;
}

bool UITask::getFavourite(int index, mishmesh::ContactView& out) const {
  int n = the_mesh.getNumContacts();
  int seen = 0;
  for (int i = 0; i < n; i++) {
    const ContactInfo* c = the_mesh.getContactPtrByIdx(i);
    if (c && (c->flags & 0x01)) {
      if (seen == index) { fillView(*c, out); return true; }
      seen++;
    }
  }
  return false;
}

// Raw random access + change token backing the contacts list row cache.
int UITask::contactCount() const { return the_mesh.getNumContacts(); }

bool UITask::contactAt(int idx, mishmesh::ContactView& out) const {
  const ContactInfo* c = the_mesh.getContactPtrByIdx(idx);
  if (!c) return false;
  fillView(*c, out);   // ContactView points into the live record; no full-record copy
  return true;
}

// Cheap fingerprint of the contact table. Changes whenever a contact is added or
// removed, or a field that affects a rendered row / list ordering mutates (name,
// type, flags/favourite, path length) - regardless of which subsystem changed it,
// so the list cache invalidates without hooking every mutation site. One light
// pass reading a few bytes per contact; no ~190 B record copies.
uint32_t UITask::contactsSeq() const {
  uint32_t h = 2166136261u;   // FNV-1a
  int n = the_mesh.getNumContacts();
  h = (h ^ (uint32_t)n) * 16777619u;
  for (int i = 0; i < n; i++) {
    const ContactInfo* c = the_mesh.getContactPtrByIdx(i);
    if (!c) continue;
    for (const char* p = c->name; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    h = (h ^ c->type) * 16777619u;
    h = (h ^ c->flags) * 16777619u;                  // favourite bit lives here
    h = (h ^ c->out_path_len) * 16777619u;           // hop-count display
    h = (h ^ c->id.pub_key[0]) * 16777619u;          // catches reorder/replace
  }
  return h;
}

bool UITask::setFavourite(const uint8_t* pk, bool fav) { return the_mesh.uiSetFavourite(pk, fav); }
bool UITask::renameContact(const uint8_t* pk, const char* name) { return the_mesh.uiRenameContact(pk, name); }
// mishmesh TelemetryPerm bits == firmware TELEM_PERM_* values, so pass straight through.
uint8_t UITask::getTelemetryPerms(const uint8_t* pk) const { return the_mesh.uiGetTelemetryPerms(pk); }
bool UITask::setTelemetryPerm(const uint8_t* pk, uint8_t mask, bool on) { return the_mesh.uiSetTelemetryPerm(pk, mask, on); }
bool UITask::getPath(const uint8_t* pk, uint8_t* out, uint8_t& len) const { return the_mesh.uiGetPath(pk, out, len); }
bool UITask::setPath(const uint8_t* pk, const uint8_t* path, uint8_t len) { return the_mesh.uiSetPath(pk, path, len); }

int UITask::countDiscovered() const { return the_mesh.uiDiscoveryCount(); }
bool UITask::getDiscovered(int index, mishmesh::ContactView& out) const {
  if (!the_mesh.uiGetDiscovery(index, _scratch)) return false;
  fillView(_scratch, out);
  return true;
}
bool UITask::addDiscovered(const uint8_t* pk) { return the_mesh.uiAddDiscovery(pk); }

bool UITask::startNodeDiscover(uint8_t advTypeMask) {
  the_mesh.uiStartNodeDiscover(advTypeMask);
  return true;
}
uint32_t UITask::discoverSeq() const { return the_mesh.uiDiscoverSeq(); }
bool UITask::discoverScanning() const { return the_mesh.uiDiscoverScanning(); }
int UITask::discoverResultCount() const { return the_mesh.uiDiscoverResultCount(); }
bool UITask::getDiscoverResult(int i, mishmesh::ContactsService::DiscoverResultView& out) const {
  MyMesh::UiDiscoverResult r;
  if (!the_mesh.uiGetDiscoverResult(i, r)) return false;
  memcpy(_discoverKey, r.pubkey, mishmesh::PUBKEY_LEN);
  out.pubKey = _discoverKey;
  out.type = r.type;
  out.snrX4 = r.snrX4;
  return true;
}

int UITask::countRecentAdverts() const { return the_mesh.uiRecentAdvertCount(); }
bool UITask::getRecentAdvert(int index, mishmesh::ContactView& out) const {
  if (!the_mesh.uiGetRecentAdvert(index, _scratch)) return false;
  fillView(_scratch, out);
  return true;
}
bool UITask::isContact(const uint8_t* pk) const { return the_mesh.lookupContactByPubKey(pk, 6) != nullptr; }

bool UITask::selfLocation(int32_t& lat, int32_t& lon) const {
  if (!_sensors) return false;
  lat = (int32_t)(_sensors->node_lat * 1e6);
  lon = (int32_t)(_sensors->node_lon * 1e6);
  return lat != 0 || lon != 0;
}

bool UITask::requestTelemetry(const uint8_t* pk) { return the_mesh.uiRequestTelemetry(pk); }
bool UITask::resetPath(const uint8_t* pk) {
  ContactInfo* c = the_mesh.lookupContactByPubKey(pk, 6);
  if (!c) return false;
  the_mesh.resetPathTo(*c);
  the_mesh.uiPersistContacts();
  return true;
}
bool UITask::clearConversation(const uint8_t* pk) { return the_mesh.uiClearConversation(pk); }
bool UITask::deleteContact(const uint8_t* pk) { return the_mesh.uiDeleteContact(pk); }

uint32_t UITask::telemetrySeq() const { return the_mesh.uiLastTelemetry().seq; }
bool UITask::latestTelemetry(const uint8_t* pk, mishmesh::TelemetryView& out) const {
  const MyMesh::TelemetryLatch& l = the_mesh.uiLastTelemetry();
  if (memcmp(l.pubkey, pk, 6) != 0 || l.len == 0) { out.valid = false; out.count = 0; return false; }
  mishmesh::decodeTelemetry(l.lpp, l.len, out);
  return out.valid;
}

bool UITask::ping(const uint8_t* pk) { return the_mesh.uiPing(pk); }
uint32_t UITask::pingSeq() const { return the_mesh.uiLastPing().seq; }
bool UITask::latestPing(const uint8_t* pk, mishmesh::PingView& out) const {
  const MyMesh::PingLatch& l = the_mesh.uiLastPing();
  if (memcmp(l.pubkey, pk, 6) != 0) { out.replied = false; out.rttMs = 0; out.hops = 0; out.snrUs = 0; out.snrThem = 0; return false; }
  out.replied = l.replied; out.rttMs = l.rttMs; out.hops = l.hops; out.snrUs = l.snrUs; out.snrThem = l.snrThem;
  return true;
}

// Room-server login. The result arrives asynchronously via
// onRoomLogin() (from MyMesh::onContactResponse), which bumps _loginSeq.
bool UITask::login(const uint8_t* pk, const char* password) {
  return the_mesh.mishmeshLogin(pk, password);
}

void UITask::onRoomLogin(const uint8_t* pubkey, bool success, bool is_admin, uint8_t perms) {
  memcpy(_loginPub, pubkey, 6);
  _loginOk = success;
  _loginAdmin = is_admin;
  _loginPerms = perms;
  _loginSeq++;
  if (success) {
    // Remember for this power cycle so re-opening the room skips the prompt.
    for (int i = 0; i < _loggedInCount; i++)
      if (memcmp(_loggedIn[i], pubkey, 6) == 0) return;
    if (_loggedInCount < MM_MAX_LOGINS) {
      memcpy(_loggedIn[_loggedInCount++], pubkey, 6);
    } else {
      memcpy(_loggedIn[0], pubkey, 6);   // ring-evict oldest
      for (int i = 0; i + 1 < MM_MAX_LOGINS; i++) memcpy(_loggedIn[i], _loggedIn[i + 1], 6);
      memcpy(_loggedIn[MM_MAX_LOGINS - 1], pubkey, 6);
    }
  }
}

bool UITask::loginResult(const uint8_t* pk, bool& ok, bool& isAdmin, uint8_t& perms) const {
  if (memcmp(_loginPub, pk, 6) != 0) return false;
  ok = _loginOk; isAdmin = _loginAdmin; perms = _loginPerms;
  return true;
}

bool UITask::isLoggedIn(const uint8_t* pk) const {
  for (int i = 0; i < _loggedInCount; i++)
    if (memcmp(_loggedIn[i], pk, 6) == 0) return true;
  return false;
}

// admin CLI command channel. The reply arrives asynchronously and is latched
// in _cliReplies by onMessageRecv; we poll it like telemetry.
bool UITask::sendCliCommand(const uint8_t* pk, const char* cmd) {
  return the_mesh.mishmeshSendCli(pk, cmd);
}
uint32_t UITask::cliSeq() const { return _cliReplies.seq(); }
bool UITask::cliResult(const uint8_t* pk, uint32_t afterSeq, bool& ok, const char*& response) const {
  const char* r = _cliReplies.newest(pk, afterSeq);
  if (r == nullptr) return false;
  response = r;
  ok = true;
  return true;
}

// repeater status: request via the_mesh, decode the latched 56 raw bytes by
// offset into the framework-agnostic view (companion + repeater are both little-endian).
bool UITask::requestStatus(const uint8_t* pk) { return the_mesh.uiRequestStatus(pk); }
uint32_t UITask::statusSeq() const { return the_mesh.uiLastStatus().seq; }
bool UITask::latestStatus(const uint8_t* pk, mishmesh::RepeaterStatusView& out) const {
  const MyMesh::StatusLatch& l = the_mesh.uiLastStatus();
  if (memcmp(l.pubkey, pk, 6) != 0 || l.len < MyMesh::MM_STATUS_MAX) { out.valid = false; return false; }
  const uint8_t* d = l.raw;
  memcpy(&out.battMilliVolts, d + 0,  2);
  memcpy(&out.txQueueLen,     d + 2,  2);
  memcpy(&out.noiseFloor,     d + 4,  2);
  memcpy(&out.lastRssi,       d + 6,  2);
  memcpy(&out.packetsRecv,    d + 8,  4);
  memcpy(&out.packetsSent,    d + 12, 4);
  memcpy(&out.airTxSecs,      d + 16, 4);
  memcpy(&out.upTimeSecs,     d + 20, 4);
  memcpy(&out.sentFlood,      d + 24, 4);
  memcpy(&out.sentDirect,     d + 28, 4);
  memcpy(&out.recvFlood,      d + 32, 4);
  memcpy(&out.recvDirect,     d + 36, 4);
  memcpy(&out.errEvents,      d + 40, 2);
  memcpy(&out.lastSnrX4,      d + 42, 2);
  memcpy(&out.directDups,     d + 44, 2);
  memcpy(&out.floodDups,      d + 46, 2);
  memcpy(&out.airRxSecs,      d + 48, 4);
  memcpy(&out.recvErrors,     d + 52, 4);
  out.valid = true;
  return true;
}
uint32_t UITask::loginClock(const uint8_t* pk) const { return the_mesh.uiLoginClock(pk); }

// repeater ACL: request via the_mesh, decode latched 7-byte entries (6 pubkey + 1 perms).
bool UITask::requestAccessList(const uint8_t* pk) { return the_mesh.uiRequestAccessList(pk); }
uint32_t UITask::accessListSeq() const { return the_mesh.uiLastAcl().seq; }
bool UITask::latestAccessList(const uint8_t* pk, mishmesh::AccessListView& out) const {
  const MyMesh::AclLatch& l = the_mesh.uiLastAcl();
  if (memcmp(l.pubkey, pk, 6) != 0) { out.valid = false; return false; }
  int n = l.len / 7; if (n > mishmesh::MAX_ACL) n = mishmesh::MAX_ACL;
  out.count = (uint8_t)n;
  for (int i = 0; i < n; i++) { memcpy(out.entries[i].pubkey, &l.raw[i*7], 6); out.entries[i].perms = l.raw[i*7+6]; }
  out.valid = true;
  return true;
}

// Ed25519 keygen: delegates to the firmware seam (MyMesh::uiMakeIdentityHex).
bool UITask::makeIdentityHex(const char* seedHex, char* out, int outCap) {
  return the_mesh.uiMakeIdentityHex(seedHex, out, outCap);
}

mishmesh::AutoAddConfig UITask::getAutoAdd() const {
  NodePrefs* p = the_mesh.getNodePrefs();
  mishmesh::AutoAddConfig c;
  // manual_add_contacts bit0: 0 = auto-add everything, 1 = only the selected kinds.
  c.autoAddAll  = (p->manual_add_contacts & 1) == 0;
  c.addChat     = (p->autoadd_config & AUTO_ADD_CHAT) != 0;
  c.addRepeater = (p->autoadd_config & AUTO_ADD_REPEATER) != 0;
  c.addRoom     = (p->autoadd_config & AUTO_ADD_ROOM_SERVER) != 0;
  c.addSensor   = (p->autoadd_config & AUTO_ADD_SENSOR) != 0;
  c.overwriteOldest = (p->autoadd_config & AUTO_ADD_OVERWRITE_OLDEST) != 0;
  c.maxHops = p->autoadd_max_hops;
  c.notifyWhenFull = p->contacts_full_notify != 0;
  return c;
}
void UITask::setAutoAdd(const mishmesh::AutoAddConfig& c) {
  NodePrefs* p = the_mesh.getNodePrefs();
  p->manual_add_contacts = c.autoAddAll ? 0 : 1;   // bit0: 0 = add all, 1 = selected kinds
  uint8_t v = 0;
  if (c.addChat) v |= AUTO_ADD_CHAT;
  if (c.addRepeater) v |= AUTO_ADD_REPEATER;
  if (c.addRoom) v |= AUTO_ADD_ROOM_SERVER;
  if (c.addSensor) v |= AUTO_ADD_SENSOR;
  if (c.overwriteOldest) v |= AUTO_ADD_OVERWRITE_OLDEST;
  p->autoadd_config = v;
  p->autoadd_max_hops = c.maxHops;
  p->contacts_full_notify = c.notifyWhenFull ? 1 : 0;
  the_mesh.savePrefs();
}

int UITask::removeNonChat() {
  // Unbounded: re-scan from index 0 each time (removeContact compacts the array,
  // so a fixed snapshot would silently cap at its size - MAX_CONTACTS is 350 here).
  int removed = 0;
  bool found = true;
  while (found) {
    found = false;
    int n = the_mesh.getNumContacts();
    for (int i = 0; i < n; i++) {
      const ContactInfo* p = the_mesh.getContactPtrByIdx(i);
      if (p && p->type != ADV_TYPE_CHAT) {
        _scratch = *p;   // removeContact() mutates the table; work from a copy
        ContactInfo* c = the_mesh.lookupContactByPubKey(_scratch.id.pub_key, 6);
        if (c && the_mesh.removeContact(*c)) { removed++; found = true; }
        break;  // array shifted; restart scan
      }
    }
  }
  if (removed) the_mesh.uiPersistContacts();
  return removed;
}
int UITask::removeNonFavourites() {
  // Same unbounded rescan as removeNonChat, but keeps only favourites (flags bit0).
  int removed = 0;
  bool found = true;
  while (found) {
    found = false;
    int n = the_mesh.getNumContacts();
    for (int i = 0; i < n; i++) {
      const ContactInfo* p = the_mesh.getContactPtrByIdx(i);
      if (p && (p->flags & 0x01) == 0) {
        _scratch = *p;   // removeContact() mutates the table; work from a copy
        ContactInfo* c = the_mesh.lookupContactByPubKey(_scratch.id.pub_key, 6);
        if (c && the_mesh.removeContact(*c)) { removed++; found = true; }
        break;  // array shifted; restart scan
      }
    }
  }
  if (removed) the_mesh.uiPersistContacts();
  return removed;
}
int UITask::removeAll() {
  int removed = 0;
  ContactInfo tmp;
  while (the_mesh.getNumContacts() > 0) {
    const ContactInfo* p = the_mesh.getContactPtrByIdx(0);
    if (!p) break;
    tmp = *p;   // removeContact() mutates the table; work from a copy
    ContactInfo* c = the_mesh.lookupContactByPubKey(tmp.id.pub_key, 6);
    if (c && the_mesh.removeContact(*c)) removed++; else break;
  }
  if (removed) the_mesh.uiPersistContacts();
  return removed;
}

// --- MessagesService implementation ---

const char* UITask::MsgSvc::nameFor(const mishmesh::ConvoKey& k) const {
  static char buf[34];
  if (k.type == 1) {
    ChannelDetails cd;
    // Empty name (cleared/unnamed slot) falls through to "#idx", never blank.
    if (the_mesh.getChannel(k.id[0], cd) && cd.name[0] != '\0') {
      snprintf(buf, sizeof(buf), "%s", cd.name); return buf;
    }
    snprintf(buf, sizeof(buf), "#%u", (unsigned)k.id[0]); return buf;
  }
  ContactInfo* c = the_mesh.lookupContactByPubKey(k.id, 6);
  if (c) { snprintf(buf, sizeof(buf), "%s", c->name); return buf; }
  snprintf(buf, sizeof(buf), "%02X%02X", k.id[0], k.id[1]); return buf;
}

int UITask::MsgSvc::convoCount() const { return store->convoCount(); }

bool UITask::MsgSvc::getConvo(int i, mishmesh::ConvoView& out) const {
  mishmesh::ConvoSummary c;
  if (!store->getConvo(i, c)) return false;
  out.key       = c.key;
  out.isChannel = c.key.type == 1;
  out.name      = nameFor(c.key);
  out.lastTime  = c.lastTime;
  out.unread    = c.unread;
  out.notifyUnread = c.notifyUnread;
  // preview: the store keeps a truncated last-message preview per convo in RAM
  // (ConvoSummary.preview) precisely so the list never reads flash per row.
  // Reading the last message via getMessage() here streams the whole chat log
  // from flash for every visible row on every navigation - pathologically slow.
  // Copy into a static buffer so the returned pointer outlives the local `c`.
  static char prevBuf[48];
  size_t n = 0;
  while (c.preview[n] && n < sizeof(prevBuf) - 1) { prevBuf[n] = c.preview[n]; n++; }
  prevBuf[n] = '\0';
  out.preview = prevBuf;
  return true;
}

uint16_t UITask::MsgSvc::totalUnread() const { return store->totalUnread(); }
uint16_t UITask::MsgSvc::totalNotifyUnread() const { return store->totalNotifyUnread(); }
int  UITask::MsgSvc::messageCount(const mishmesh::ConvoKey& k) const { return store->messageCount(k); }

bool UITask::MsgSvc::getMessage(const mishmesh::ConvoKey& k, int i, mishmesh::MessageView& out) const {
  mishmesh::MsgRecord r;
  if (!store->getMessage(k, i, r)) return false;
  buildView(r, k, out);
  return true;
}

// Single sequential flash pass over a chat's log, converting each record to a
// MessageView, O(n) vs n separate getMessage() calls, used for full-thread
// relayout on chat open. The view (and its static text buffer) is valid only
// during the visitor call.
void UITask::MsgSvc::forEachMessage(const mishmesh::ConvoKey& k, MsgVisitor visit, void* ctx) const {
  struct Ctx { const MsgSvc* self; mishmesh::ConvoKey k; MsgVisitor v; void* c; } cx{ this, k, visit, ctx };
  store->forEachMessage(k, [](void* p, int idx, const mishmesh::MsgRecord& r) {
    auto* cx = static_cast<Ctx*>(p);
    mishmesh::MessageView mv;
    cx->self->buildView(r, cx->k, mv);
    cx->v(cx->c, idx, mv);
  }, &cx);
}

void UITask::MsgSvc::buildView(const mishmesh::MsgRecord& r, const mishmesh::ConvoKey& k,
                               mishmesh::MessageView& out) const {
  out.outbound    = r.kind != mishmesh::KIND_INBOUND;
  out.isChannel   = k.type == 1;
  out.kind        = r.kind;
  out.senderTime  = r.senderTime;
  out.localTime   = r.localTime;
  out.status      = r.status;
  out.tripTimeMs  = r.tripTimeMs;
  out.heardCount  = r.heardCount;
  out.snrx4       = r.snrx4;
  out.hops        = r.hops;
  out.path        = r.path;
  out.pathLen     = r.pathLen;
  // Surface the live auto-retry attempt for a still-pending DM (drives the
  // "Retrying N/5" label in the thread view).
  out.retryAttempt = 0;
  if (retry && out.outbound && !out.isChannel && r.status == mishmesh::ST_PENDING) {
    uint8_t a = 0;
    if (retry->attemptsFor(k, r.senderTime, a)) out.retryAttempt = a;
  }

  // copy text to null-terminated buffer; for inbound channel split "name: body"
  static char textBuf[mishmesh::MAX_TEXT + 1];
  static char senderBuf[34];
  uint16_t n = r.textLen < mishmesh::MAX_TEXT ? r.textLen : (uint16_t)mishmesh::MAX_TEXT;
  memcpy(textBuf, r.text, n);
  textBuf[n] = '\0';
  out.senderName = "";
  out.text       = textBuf;
  // Channels and room-server posts both carry the sender inline as "Name: body"
  // (rooms are stored that way in MyMesh::queueMessage). Split so the thread can
  // caption each inbound post. isChannel stays false for rooms so their outbound
  // posts keep DM-style ACK/retry status.
  bool splitSender = r.kind == mishmesh::KIND_INBOUND &&
                     (k.type == 1 || the_mesh.mishmeshIsRoomConvo(k));
  if (splitSender) {
    char* sep = strstr(textBuf, ": ");
    if (sep) {
      *sep = '\0';
      snprintf(senderBuf, sizeof(senderBuf), "%s", textBuf);
      out.senderName = senderBuf;
      out.text       = sep + 2;
    }
  }
}

void UITask::MsgSvc::setActiveConvo(const mishmesh::ConvoKey& k) { store->setActiveConvo(k); }
void UITask::MsgSvc::clearActiveConvo() { store->clearActiveConvo(); }
int  UITask::MsgSvc::repeatCount(const mishmesh::ConvoKey& k, int m) const { return store->repeatCount(k, m); }

bool UITask::MsgSvc::getRepeat(const mishmesh::ConvoKey& k, int m, int r, mishmesh::RepeatView& out) const {
  mishmesh::RepeatRec rr;
  if (!store->getRepeat(k, m, r, rr)) return false;
  out.hops    = rr.hops;
  out.snrx4   = rr.snrx4;
  out.path    = rr.path;
  out.pathLen = rr.pathLen;
  return true;
}

bool UITask::MsgSvc::resolveHop(const uint8_t* hash, uint8_t hashSize, const char*& name, uint8_t& knownCount) const {
  static char buf[34]; knownCount = 0; name = "";
  int n = the_mesh.getNumContacts();
  bool hasFirst = false;
  for (int i = 0; i < n; i++) {
    const ContactInfo* ci = the_mesh.getContactPtrByIdx(i);
    if (!ci) continue;
    if (memcmp(ci->id.pub_key, hash, hashSize) == 0) {
      if (!hasFirst) { snprintf(buf, sizeof(buf), "%s", ci->name); hasFirst = true; }
      knownCount++;
    }
  }
  // Fall back to the Discover feed (adverts heard but not added as contacts) so a
  // repeater we've seen advertise still resolves to a name instead of a bare hex
  // hash. Contacts win; discoveries don't bump knownCount (it counts contacts).
  if (!hasFirst) {
    ContactInfo ci;
    int d = the_mesh.uiDiscoveryCount();
    for (int i = 0; i < d; i++) {
      if (!the_mesh.uiGetDiscovery(i, ci)) continue;
      if (memcmp(ci.id.pub_key, hash, hashSize) == 0) {
        snprintf(buf, sizeof(buf), "%s", ci.name); hasFirst = true; break;
      }
    }
  }
  name = hasFirst ? buf : "";
  return hasFirst;
}

void UITask::MsgSvc::deleteMessage(const mishmesh::ConvoKey& k, int i) { store->deleteMessage(k, i); }
void UITask::MsgSvc::clearConvo(const mishmesh::ConvoKey& k) { store->clearConvo(k); }
void UITask::MsgSvc::deleteConvo(const mishmesh::ConvoKey& k) {
#ifdef MAX_GROUP_CHANNELS
  if (k.type == 1) {                       // leaving a channel: free the mesh slot, not just the chat
    ChannelDetails empty;
    memset(&empty, 0, sizeof(empty));      // zero name + secret = the protocol's "delete channel" form
    if (the_mesh.setChannel(k.id[0], empty)) the_mesh.getStore()->saveChannels(&the_mesh);
  }
#endif
  store->deleteConvo(k);
}
void UITask::MsgSvc::markUnread(const mishmesh::ConvoKey& k) { store->markUnread(k); }
void UITask::MsgSvc::markAllRead() { store->markAllRead(); }
uint32_t UITask::MsgSvc::seq() const { return store->seq(); }

// Per-chat region storage key: "rgc<idx>" for channels, "rg_<12 hex>" for DMs
// (the 6-byte pubkey prefix). Empty/absent value means "None" (node default).
static void regionStorageKey(const mishmesh::ConvoKey& k, char* buf, size_t n) {
  if (k.type == 1) snprintf(buf, n, "rgc%u", (unsigned)k.id[0]);
  else snprintf(buf, n, "rg_%02x%02x%02x%02x%02x%02x",
                k.id[0], k.id[1], k.id[2], k.id[3], k.id[4], k.id[5]);
}

int UITask::MsgSvc::region(const mishmesh::ConvoKey& k, char* dst, int cap) const {
  if (dst && cap > 0) dst[0] = 0;
  if (!storage || !dst || cap <= 1) return 0;
  char key[20];
  regionStorageKey(k, key, sizeof(key));
  uint8_t want = (uint8_t)((cap - 1) < 30 ? (cap - 1) : 30);
  uint8_t got = storage->load(key, (uint8_t*)dst, want);
  dst[got] = 0;
  return (int)strlen(dst);   // a 1-byte 0 "cleared" marker reads back as length 0
}

void UITask::MsgSvc::setRegion(const mishmesh::ConvoKey& k, const char* name) {
  if (!storage) return;
  char key[20];
  regionStorageKey(k, key, sizeof(key));
  char tmp[31];
  int len = 0;
  if (name) for (; name[len] && len < 30; len++) tmp[len] = name[len];
  if (len == 0) { uint8_t zero = 0; storage->save(key, &zero, 1); return; }   // cleared marker
  storage->save(key, (const uint8_t*)tmp, (uint8_t)len);
}

// Per-chat notification-level storage key: "nfc<idx>" for channels,
// "nf_<12 hex>" for DMs. Absent value means All (the default).
static void notifyStorageKey(const mishmesh::ConvoKey& k, char* buf, size_t n) {
  if (k.type == 1) snprintf(buf, n, "nfc%u", (unsigned)k.id[0]);
  else snprintf(buf, n, "nf_%02x%02x%02x%02x%02x%02x",
                k.id[0], k.id[1], k.id[2], k.id[3], k.id[4], k.id[5]);
}

mishmesh::NotifyLevel UITask::MsgSvc::notifyLevel(const mishmesh::ConvoKey& k) const {
  if (!storage) return mishmesh::NotifyLevel::All;
  char key[20]; notifyStorageKey(k, key, sizeof(key));
  uint8_t b = 0;
  uint8_t got = storage->load(key, &b, 1);
  if (got == 0 || b > (uint8_t)mishmesh::NotifyLevel::Mute) return mishmesh::NotifyLevel::All;
  return (mishmesh::NotifyLevel)b;
}

void UITask::MsgSvc::setNotifyLevel(const mishmesh::ConvoKey& k, mishmesh::NotifyLevel lvl) {
  if (!storage) return;
  char key[20]; notifyStorageKey(k, key, sizeof(key));
  uint8_t b = (uint8_t)lvl;
  storage->save(key, &b, 1);   // All writes a 0 byte that loads back as the default
}

// Per-chat ringtone storage key: "sfc<idx>" for channels, "sf_<12 hex>" for DMs.
// Absent value means Default (0) -> fall through to the per-type default.
static void soundStorageKey(const mishmesh::ConvoKey& k, char* buf, size_t n) {
  if (k.type == 1) snprintf(buf, n, "sfc%u", (unsigned)k.id[0]);
  else snprintf(buf, n, "sf_%02x%02x%02x%02x%02x%02x",
                k.id[0], k.id[1], k.id[2], k.id[3], k.id[4], k.id[5]);
}

uint8_t UITask::MsgSvc::chatSound(const mishmesh::ConvoKey& k) const {
  if (!storage) return 0;
  char key[20]; soundStorageKey(k, key, sizeof(key));
  uint8_t b = 0;
  uint8_t got = storage->load(key, &b, 1);
  return got == 0 ? 0 : b;
}

void UITask::MsgSvc::setChatSound(const mishmesh::ConvoKey& k, uint8_t encoded) {
  if (!storage) return;
  char key[20]; soundStorageKey(k, key, sizeof(key));
  storage->save(key, &encoded, 1);   // 0 (Default) writes a 0 byte that reads back as Default
}

// Per-chat wake override key: "wkc<idx>" for channels, "wk_<12 hex>" for DMs.
// Absent value (0) reads back as Default -> follow the global toggle.
static void wakeStorageKey(const mishmesh::ConvoKey& k, char* buf, size_t n) {
  if (k.type == 1) snprintf(buf, n, "wkc%u", (unsigned)k.id[0]);
  else snprintf(buf, n, "wk_%02x%02x%02x%02x%02x%02x",
                k.id[0], k.id[1], k.id[2], k.id[3], k.id[4], k.id[5]);
}

mishmesh::WakeOverride UITask::MsgSvc::chatWake(const mishmesh::ConvoKey& k) const {
  if (!storage) return mishmesh::WakeOverride::Default;
  char key[20]; wakeStorageKey(k, key, sizeof(key));
  uint8_t b = 0;
  uint8_t got = storage->load(key, &b, 1);
  if (got == 0 || b > (uint8_t)mishmesh::WakeOverride::Off) return mishmesh::WakeOverride::Default;
  return (mishmesh::WakeOverride)b;
}

void UITask::MsgSvc::setChatWake(const mishmesh::ConvoKey& k, mishmesh::WakeOverride v) {
  if (!storage) return;
  char key[20]; wakeStorageKey(k, key, sizeof(key));
  uint8_t b = (uint8_t)v;
  storage->save(key, &b, 1);   // Default writes a 0 byte that reads back as Default
}

// Global Messages settings. autoRetry/autoResetPath have no firmware mechanism
// yet, so they live only as a UI bitmask in AppletStorage ("msgcfg"). directAcks
// maps onto NodePrefs.multi_acks (0 -> 1 ack, 1 -> 2 acks).
#define MSGCFG_AUTO_RETRY      0x01
#define MSGCFG_AUTO_RESET_PATH 0x02
#define MSGCFG_SUPPRESS_WAKE   0x04
#define MSGCFG_OPEN_AT_UNREAD  0x08

mishmesh::MessagesConfig UITask::MsgSvc::getMessagesConfig() const {
  if (!_msgFlagsLoaded) {                 // load the file once, then serve from RAM
    _msgFlags = 0;
    if (storage) storage->load("msgcfg", &_msgFlags, 1);
    _msgFlagsLoaded = true;
  }
  if (!_repeatLoaded) {                   // {interval, ring-out} minutes
    if (storage) storage->load("rmndr", _repeat, 2);   // absent: defaults stand
    _repeatLoaded = true;
  }
  mishmesh::MessagesConfig c;
  c.autoRetry     = (_msgFlags & MSGCFG_AUTO_RETRY) != 0;
  c.autoResetPath = (_msgFlags & MSGCFG_AUTO_RESET_PATH) != 0;
  NodePrefs* p = the_mesh.getNodePrefs();
  c.directAcks = (p && p->multi_acks >= 1) ? 2 : 1;
  c.wakeOnMessage = (_msgFlags & MSGCFG_SUPPRESS_WAKE) == 0;   // absent bit = wake on (default)
  c.openAtUnread  = (_msgFlags & MSGCFG_OPEN_AT_UNREAD) != 0;
  c.repeatMins     = _repeat[0];
  c.repeatStopMins = _repeat[1];
  return c;
}

void UITask::MsgSvc::setMessagesConfig(const mishmesh::MessagesConfig& c) {
  uint8_t flags = 0;
  if (c.autoRetry)     flags |= MSGCFG_AUTO_RETRY;
  if (c.autoResetPath) flags |= MSGCFG_AUTO_RESET_PATH;
  if (!c.wakeOnMessage) flags |= MSGCFG_SUPPRESS_WAKE;
  if (c.openAtUnread)   flags |= MSGCFG_OPEN_AT_UNREAD;
  if (storage) storage->save("msgcfg", &flags, 1);
  _msgFlags = flags; _msgFlagsLoaded = true;   // keep the cache hot
  uint8_t rep[2] = { c.repeatMins, c.repeatStopMins };
  if (rep[0] != _repeat[0] || rep[1] != _repeat[1] || !_repeatLoaded) {
    if (storage) storage->save("rmndr", rep, 2);
    _repeat[0] = rep[0]; _repeat[1] = rep[1]; _repeatLoaded = true;
  }
  NodePrefs* p = the_mesh.getNodePrefs();
  if (p) {
    p->multi_acks = (c.directAcks >= 2) ? 1 : 0;
    the_mesh.savePrefs();
  }
}

// --- auto-retry glue: the engine's decisions executed against the radio/store ---
void UITask::RetryGlue::retransmit(const mishmesh::ConvoKey& k, uint32_t senderTime,
                                   uint8_t attempt, bool resetPath) {
  the_mesh.mishmeshRetransmit(k, senderTime, attempt, resetPath);
}
void UITask::RetryGlue::markFailed(const mishmesh::ConvoKey& k, uint32_t senderTime) {
  if (store) store->markFailed(k, senderTime);
}

// Derives the 16-byte flood-scope key for a chat's region, matching the firmware
// convention (sha256 of "#"+name, truncated to 16B - same as default scope and
// hashtag channels). Returns false when the chat has no region (use node default).
static bool resolveRegionScope(const mishmesh::MessagesService& svc,
                               const mishmesh::ConvoKey& k, uint8_t out16[16]) {
  char name[31];
  if (svc.region(k, name, sizeof(name)) <= 0) return false;
  char named[33];
  snprintf(named, sizeof(named), "#%s", name);
  mesh::Utils::sha256(out16, 16, (const uint8_t*)named, (int)strlen(named));
  return true;
}

bool UITask::MsgSvc::sendText(const mishmesh::ConvoKey& k, const char* text) {
  uint8_t scope[16];
  bool scoped = resolveRegionScope(*this, k, scope);
  uint32_t senderTime = 0;
  if (!the_mesh.mishmeshSendText(k, text, scoped ? scope : nullptr, &senderTime)) return false;
  // Auto-retry watches only what this session sent: registering here (and never
  // from a sweep of the logs) is what keeps old undelivered records settled.
  if (retry && k.type == 0 && senderTime) retry->track(k, senderTime, millis());
  return true;
}

const uint8_t* UITask::MsgSvc::publicPsk() {
  // 8b3387e9c5cdea6ac9e5edbaa115cd72 - the well-known public-channel key.
  static const uint8_t k[16] = {
    0x8b,0x33,0x87,0xe9,0xc5,0xcd,0xea,0x6a,
    0xc9,0xe5,0xed,0xba,0xa1,0x15,0xcd,0x72,
  };
  return k;
}

int UITask::MsgSvc::freeChannelSlot() const {
#ifdef MAX_GROUP_CHANNELS
  ChannelDetails ch;
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    if (!the_mesh.getChannel(i, ch)) continue;
    bool empty = true;                          // unused slot = all-zero secret
    for (int b = 0; b < PUB_KEY_SIZE; b++) if (ch.channel.secret[b]) { empty = false; break; }
    if (empty) return i;
  }
#endif
  return -1;
}

mishmesh::ChanResult UITask::MsgSvc::setSecret(const char* name, const uint8_t secret16[16]) {
#ifdef MAX_GROUP_CHANNELS
  // Already joined this exact key? Reuse its slot instead of allocating a second
  // one - a duplicate slot would split send (newest slot) from receive
  // (findChannelIdx picks the lowest-index match).
  mesh::GroupChannel probe;
  memset(&probe, 0, sizeof(probe));
  memcpy(probe.secret, secret16, 16);
  int existing = the_mesh.findChannelIdx(probe);
  if (existing >= 0) {
    if (store) store->ensureChannel((uint8_t)existing);   // surface the chat
    return mishmesh::ChanResult::Duplicate;
  }
#endif
  int idx = freeChannelSlot();
  if (idx < 0) return mishmesh::ChanResult::Full;
  ChannelDetails ch;
  memset(&ch, 0, sizeof(ch));
  StrHelper::strncpy(ch.name, name, sizeof(ch.name));
  memcpy(ch.channel.secret, secret16, 16);      // 128-bit; setChannel computes the hash
  if (!the_mesh.setChannel(idx, ch)) return mishmesh::ChanResult::Error;
  the_mesh.getStore()->saveChannels(&the_mesh);
  if (store) store->ensureChannel((uint8_t)idx); // seed the chat so it shows in Chats
  return mishmesh::ChanResult::Ok;
}

mishmesh::ChanResult UITask::MsgSvc::createPrivateChannel(const char* name) {
  if (!name || !name[0]) return mishmesh::ChanResult::Invalid;
  uint8_t secret[16];
  the_mesh.getRNG()->random(secret, sizeof(secret));
  return setSecret(name, secret);
}

mishmesh::ChanResult UITask::MsgSvc::joinPrivateChannel(const char* name, const char* keyHex) {
  if (!name || !name[0]) return mishmesh::ChanResult::Invalid;
  // Accept exactly 32 hex chars (stripping nothing; the applet validates charset).
  if (!keyHex) return mishmesh::ChanResult::Invalid;
  size_t n = strlen(keyHex);
  if (n != 32) return mishmesh::ChanResult::Invalid;
  uint8_t secret[16];
  if (!mesh::Utils::fromHex(secret, sizeof(secret), keyHex)) return mishmesh::ChanResult::Invalid;
  return setSecret(name, secret);
}

mishmesh::ChanResult UITask::MsgSvc::joinPublicChannel() {
  if (publicChannelJoined()) return mishmesh::ChanResult::Duplicate;
  return setSecret("Public", publicPsk());
}

mishmesh::ChanResult UITask::MsgSvc::joinHashtagChannel(const char* hashtag) {
  if (!hashtag || !hashtag[0]) return mishmesh::ChanResult::Invalid;
  const char* base = (hashtag[0] == '#') ? hashtag + 1 : hashtag;   // strip one leading #
  if (!base[0]) return mishmesh::ChanResult::Invalid;
  char named[33];                                                    // "#" + up to 31-char base + NUL
  snprintf(named, sizeof(named), "#%s", base);                       // display + hash input
  uint8_t secret[16];
  mesh::Utils::sha256(secret, sizeof(secret),
                      (const uint8_t*)named, (int)strlen(named));     // first 16 bytes
  return setSecret(named, secret);
}

bool UITask::MsgSvc::publicChannelJoined() const {
#ifdef MAX_GROUP_CHANNELS
  ChannelDetails ch;
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    if (!the_mesh.getChannel(i, ch)) continue;
    if (memcmp(ch.channel.secret, publicPsk(), 16) == 0) return true;
  }
#endif
  return false;
}

bool UITask::MsgSvc::channelKeyHex(const mishmesh::ConvoKey& k, char* dst, int cap) const {
  if (dst && cap > 0) dst[0] = 0;
  if (k.type != 1 || !dst || cap < 33) return false;   // channels only; 32 hex + NUL
  ChannelDetails cd;
  if (!the_mesh.getChannel(k.id[0], cd)) return false;
  mesh::Utils::toHex(dst, cd.channel.secret, 16);       // first 16 bytes = the PSK
  return true;
}

// The contacts file is not reserved for at its full MAX_CONTACTS size (that
// alone would leave a 100 KB partition no room for messages), so the logs give
// way each time it is about to grow.
void UITask::makeRoomForContacts() {
  DataStore* ds = the_mesh.getStore();
  uint32_t bs = _backend.blockSize();
  if (!ds || bs == 0) return;
  uint32_t next = (uint32_t)the_mesh.getNumContacts() * CONTACT_REC_BYTES;
  _msgStore.makeRoom(mishmesh::rewriteGrowth(sharedFileSize(ds, "/contacts3"), next, bs));
}

// --- MishmeshStorage: filesystem key->blob persistence for applets ---
// Files live under /mm/<key> on the secondary FS (fallback primary), capped at 128 B.

static void mmPath(char* buf, size_t size, const char* key) {
  snprintf(buf, size, "/mm/%s", key);
}

uint8_t UITask::MishmeshStorage::load(const char* key, uint8_t* dst, uint8_t cap) {
  if (!ds || !key || !dst || cap == 0) return 0;
  FILESYSTEM* fs = ds->getSecondaryFS() ? ds->getSecondaryFS() : ds->getPrimaryFS();
  if (!fs) return 0;
  char path[40];
  mmPath(path, sizeof(path), key);
  File f = ds->openRead(fs, path);
  if (!f) return 0;
  uint8_t toRead = cap < 128 ? cap : 128;
  uint8_t n = (uint8_t)f.read(dst, toRead);
  f.close();
  return n;
}

bool UITask::MishmeshStorage::save(const char* key, const uint8_t* src, uint8_t len) {
  if (!ds || !key || !src || len == 0) return false;
  FILESYSTEM* fs = ds->getSecondaryFS() ? ds->getSecondaryFS() : ds->getPrimaryFS();
  if (!fs) return false;
  fs->mkdir("/mm");
  char path[40];
  mmPath(path, sizeof(path), key);
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  fs->remove(path);
  File f = fs->open(path, FILE_O_WRITE);
#elif defined(RP2040_PLATFORM)
  File f = fs->open(path, "w");
#else
  File f = fs->open(path, "w", true);
#endif
  if (!f) return false;
  uint8_t toWrite = len < 128 ? len : 128;
  size_t w = f.write(src, toWrite);
  f.close();
  return w == (size_t)toWrite;
}
