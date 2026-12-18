#ifdef MISHMESH_TOUCH_UI

#include "RemoteScreens.h"
#include "ContactRow.h"
#include "Ui.h"
#include <stdio.h>
#include <string.h>
#include <mishmesh/applets/settings/RadioDraft.h>
#include <mishmesh/applets/settings/RadioFormat.h>
#include <mishmesh/applets/settings/RadioPresets.h>
#include <mishmesh/core/ContactLogic.h>
#include <mishmesh/core/Duration.h>
#include <mishmesh/core/StrUtil.h>
#include <mishmesh/core/TimeFormat.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const uint32_t POLL_MS = 200;
static const char* const NO_REPLY = "No reply. It may be out of range.";

void RemoteScreen::begin(ContactsService* svc, AppServices* app, const uint8_t* key) {
  _svc = svc;
  _app = app;
  memcpy(_pub, key, PUBKEY_LEN);
  request();
}

lv_obj_t* RemoteScreen::openPage(Nav* nav, const char* title, Icon emptyIcon) {
  open(nav, title);
  _list = settingsList(_screen);
  _empty = emptyState(_screen, emptyIcon, "");
  return _screen;
}

static const uint32_t STATUS_TIMEOUT_MS = 20000;

void RemoteStatusScreen::request() {
  _seq = _svc->statusSeq();
  _askedAt = lv_tick_get();
  _waiting = _svc->requestStatus(_pub);
}

lv_obj_t* RemoteStatusScreen::build(Nav* nav) {
  openPage(nav, "Status", Icon::Activity);
  action(Icon::Refresh, 0);
  loading(_waiting);
  if (!_waiting) setEmptyText(_empty, "Request not sent");
  watch(POLL_MS);
  return _screen;
}

void RemoteStatusScreen::tapped(int id) {
  (void)id;
  if (_waiting) return;
  request();
  loading(_waiting);
  if (!_waiting) _nav->toast("Not sent");
}

void RemoteStatusScreen::tick() {
  if (!_waiting) return;
  RepeaterStatusView v;
  bool replied = _svc->statusSeq() != _seq && _svc->latestStatus(_pub, v) && v.valid;
  if (!replied && lv_tick_elaps(_askedAt) < STATUS_TIMEOUT_MS) return;
  _waiting = false;
  loading(false);
  if (replied) fill(v);
  // After a refresh the older numbers are still worth reading.
  else if (lv_obj_get_child_count(_list) > 0) _nav->toast("No reply");
  else setEmptyText(_empty, NO_REPLY);
}

void RemoteStatusScreen::fill(const RepeaterStatusView& v) {
  setEmptyText(_empty, "");
  lv_obj_clean(_list);
  char buf[48], more[16];
  formatDuration(buf, sizeof(buf), v.upTimeSecs);
  infoRow(_list, "Uptime", buf);
  snprintf(buf, sizeof(buf), "%.2f V", v.battMilliVolts / 1000.0);
  infoRow(_list, "Battery", buf);
  uint32_t clock = _svc->loginClock(_pub);
  if (clock != 0) {
    LocalTime t = applyTz(clock, 0);
    snprintf(buf, sizeof(buf), "%02d:%02d UTC at login", t.hour, t.minute);
    infoRow(_list, "Clock", buf);
  }
  groupGap(_list);
  snprintf(buf, sizeof(buf), "%d dBm, SNR %.1f dB", (int)v.lastRssi, v.lastSnrX4 / 4.0);
  infoRow(_list, "Last signal", buf);
  snprintf(buf, sizeof(buf), "%d dBm", (int)v.noiseFloor);
  infoRow(_list, "Noise floor", buf);
  formatDuration(buf, sizeof(buf), v.airTxSecs);
  formatDuration(more, sizeof(more), v.airRxSecs);
  lv_strcat(buf, " sent, ");
  lv_strcat(buf, more);
  lv_strcat(buf, " heard");
  infoRow(_list, "Airtime", buf);
  groupGap(_list);
  snprintf(buf, sizeof(buf), "%u (%u flood, %u direct)", (unsigned)v.packetsSent, (unsigned)v.sentFlood,
           (unsigned)v.sentDirect);
  infoRow(_list, "Sent", buf);
  snprintf(buf, sizeof(buf), "%u (%u flood, %u direct)", (unsigned)v.packetsRecv, (unsigned)v.recvFlood,
           (unsigned)v.recvDirect);
  infoRow(_list, "Received", buf);
  snprintf(buf, sizeof(buf), "%u flood, %u direct", (unsigned)v.floodDups, (unsigned)v.directDups);
  infoRow(_list, "Duplicates", buf);
  snprintf(buf, sizeof(buf), "%u", (unsigned)v.txQueueLen);
  infoRow(_list, "Queued", buf);
  snprintf(buf, sizeof(buf), "%u", (unsigned)v.recvErrors);
  infoRow(_list, "RX errors", buf);
  snprintf(buf, sizeof(buf), "0x%X", (unsigned)v.errEvents);
  infoRow(_list, "Debug flags", buf);
}

void RemoteConsoleScreen::request() {
  _log[0] = '\0';
  _cmd = RemoteCommand();
}

lv_obj_t* RemoteConsoleScreen::build(Nav* nav) {
  openPage(nav, "Command line", Icon::Terminal);
  _text = label(_list, Type::Small, Token::Text, "");
  lv_obj_set_width(_text, LV_PCT(100));
  lv_label_set_long_mode(_text, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_t* bar = box(_screen);
  lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(bar, theme::space(2), 0);
  lv_obj_t* field = tappableCard(bar, nullptr, nullptr);
  lv_obj_remove_state(field, LV_STATE_DISABLED);
  lv_obj_set_size(field, LV_PCT(100), theme::ROW_H - theme::space(3));
  lv_obj_set_style_pad_hor(field, theme::space(4), 0);
  lv_obj_align(label(field, Type::Body, Token::TextDim, "Command"), LV_ALIGN_LEFT_MID, 0, 0);
  onTap(field, 0);
  show();
  if (_cmd.busy()) watch(POLL_MS);
  return _screen;
}

void RemoteConsoleScreen::append(const char* prefix, const char* line) {
  size_t used = strlen(_log), need = strlen(prefix) + strlen(line) + 2;
  if (need >= LOG_CAP) return;
  if (used + need > LOG_CAP) {
    // The oldest whole lines make room.
    const char* keep = strchr(_log + used + need - LOG_CAP, '\n');
    keep = keep != nullptr ? keep + 1 : _log + used;
    memmove(_log, keep, strlen(keep) + 1);
    used = strlen(_log);
  }
  snprintf(_log + used, LOG_CAP - used, "%s%s\n", prefix, line);
}

void RemoteConsoleScreen::show() {
  setText(_text, _log);
  setEmptyText(_empty, _log[0] == '\0' ? "Replies show up here" : "");
  lv_obj_update_layout(_list);
  lv_obj_scroll_to_y(_list, LV_COORD_MAX, LV_ANIM_OFF);
}

void RemoteConsoleScreen::tapped(int id) {
  (void)id;
  if (_cmd.busy()) _nav->toast("Still waiting for a reply");
  else _nav->openTextEntry("Command", "", COMMAND_MAX, entered, this);
}

bool RemoteConsoleScreen::entered(void* ctx, const char* text) {
  RemoteConsoleScreen* self = (RemoteConsoleScreen*)ctx;
  if (text[0] == '\0') return true;
  self->append("> ", text);
  self->_cmd.send(self->_svc, self->_pub, text, lv_tick_get());
  return true;
}

void RemoteConsoleScreen::tick() {
  switch (_cmd.poll(lv_tick_get())) {
    case RemoteCommand::State::Replied: append("", _cmd.reply()); break;
    case RemoteCommand::State::NoReply: append("", "[no reply]"); break;
    case RemoteCommand::State::NotSent: append("", "[not sent]"); break;
    default: return;
  }
  unwatch();
  show();
}

using EnginePhase = RemoteSettingsEngine::Phase;

void RemoteFieldsScreen::request() {
  const RemoteSection& s = remoteSection(_section);
  memset(_values, 0, sizeof(_values));
  _engine.configure(_svc, _pub, s.fields, s.fieldCount, _values[0], REMOTE_VALUE_CAP, _dirty, _fetched);
  _engine.beginFetch(lv_tick_get());
}

lv_obj_t* RemoteFieldsScreen::build(Nav* nav) {
  openPage(nav, remoteSection(_section).label, Icon::Sliders);
  fill();
  watch(POLL_MS);
  return _screen;
}

void RemoteFieldsScreen::fill() {
  const RemoteSection& s = remoteSection(_section);
  _shown = _engine.phase();
  lv_obj_clean(_list);
  loading(_shown == EnginePhase::Fetching || _shown == EnginePhase::Saving);
  if (_shown == EnginePhase::Fetching) return;
  for (int i = 0; i < s.fieldCount; i++) {
    const SettingFieldDef& f = s.fields[i];
    const char* value = _engine.value(i);
    // The engine stores "?" for a field that never answered.
    bool missing = strcmp(value, "?") == 0;
    if (f.kind == SettingFieldDef::Toggle && !missing) {
      toggle(_list, f.label, i, strcmp(value, "on") == 0);
    } else if (f.setCmd == nullptr && !missing) {
      infoRow(_list, f.label, value);
    } else {
      setText(rowValue(row(_list, f.label, i, true)), missing ? "No reply" : f.getCmd == nullptr ? "Change" : value);
    }
  }
}

void RemoteFieldsScreen::store(int field, const char* value) {
  copyStr(_engine.value(field), REMOTE_VALUE_CAP, value);
  clampRemoteValue(remoteSection(_section).fields[field], _engine.value(field), REMOTE_VALUE_CAP);
  _dirty[field] = true;
  _editing = field;
  _engine.beginSave(lv_tick_get());
}

void RemoteFieldsScreen::tapped(int id) {
  const SettingFieldDef& f = remoteSection(_section).fields[id];
  const char* value = _engine.value(id);
  if (_engine.phase() == EnginePhase::Saving) return;
  if (strcmp(value, "?") == 0) {
    request();
    return;
  }
  if (f.kind == SettingFieldDef::Toggle) {
    store(id, strcmp(value, "on") == 0 ? "off" : "on");
    return;
  }
  _editing = id;
  _nav->openTextEntry(f.label, value, REMOTE_VALUE_CAP - 13, entered, this, f.kind == SettingFieldDef::Number);
}

bool RemoteFieldsScreen::entered(void* ctx, const char* text) {
  RemoteFieldsScreen* self = (RemoteFieldsScreen*)ctx;
  int i = self->_editing;
  if (strcmp(text, self->_engine.value(i)) == 0) return true;
  bool password = remoteSection(self->_section).fields[i].getCmd == nullptr;
  if (text[0] == '\0' && password) return true;
  self->store(i, text);
  return true;
}

void RemoteFieldsScreen::tick() {
  _engine.poll(_svc->cliSeq(), lv_tick_get());
  EnginePhase now = _engine.phase();
  if (now == _shown || touching()) return;
  if (_shown == EnginePhase::Saving && now == EnginePhase::Ready) {
    _nav->toast("Saved");
    if (remoteSection(_section).fields[_editing].getCmd == nullptr) _engine.value(_editing)[0] = '\0';
  } else if (now == EnginePhase::Error) {
    // Which value it holds now is unknown: ask again.
    _nav->toast("Not saved");
    request();
  }
  fill();
}

void RemoteRadioScreen::request() { _radio.begin(_svc, _pub, lv_tick_get()); }

lv_obj_t* RemoteRadioScreen::build(Nav* nav) {
  openPage(nav, "Radio", Icon::Radar);
  _save = headerButton(_header, Icon::Check, nullptr, nullptr);
  lv_obj_remove_state(_save, LV_STATE_DISABLED);
  onTap(_save, Save);
  fill();
  watch(POLL_MS);
  return _screen;
}

void RemoteRadioScreen::fill() {
  _shown = _radio.phase();
  lv_obj_clean(_list);
  loading(_shown != RemoteRadio::Phase::Ready);
  bool ready = _shown == RemoteRadio::Phase::Ready;
  if (ready && _radio.dirty()) lv_obj_remove_flag(_save, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_save, LV_OBJ_FLAG_HIDDEN);
  setEmptyText(_empty, ready && _radio.loadFailed() ? NO_REPLY : "");
  if (!ready) return;
  if (_radio.loadFailed()) {
    // Under the message; the rest of the screen stays free for it.
    row(_list, "Try again", Again, false, (int)Icon::Refresh);
    return;
  }
  const RadioConfig& c = _radio.config();
  char buf[24];
  for (int i = 0; i < FIELDS; i++) {
    RadioField f = (RadioField)i;
    if (f == RadioField::Freq || f == RadioField::Tx) groupGap(_list);
    lv_obj_t* value = rowValue(row(_list, radioFieldLabel(f), i, true));
    if (f == RadioField::Preset) {
      int p = matchPreset(c.freqMhz, c.bwKhz, c.sf, c.cr);
      setText(value, p >= 0 ? PRESETS[p].name : "Custom");
    } else {
      setText(value, formatRadioField(buf, sizeof(buf), i, c));
    }
  }
}

void RemoteRadioScreen::tapped(int id) {
  const RadioConfig& c = _radio.config();
  if (id == Again) {
    request();
  } else if (id == Save) {
    _radio.save(lv_tick_get());
  } else if (id == (int)RadioField::Freq) {
    snprintf(_typed, sizeof(_typed), "%g", (double)c.freqMhz);
    _nav->openTextEntry("Frequency (MHz)", _typed, 10, freqDone, this, true);
  } else if (id == (int)RadioField::Tx) {
    snprintf(_typed, sizeof(_typed), "%d", (int)c.txPowerDbm);
    _nav->openTextEntry("TX power (dBm)", _typed, 4, txDone, this, true);
  } else {
    _picking = (RadioField)id;
    _choices.list(_picking, c);
    _nav->openSheet(_choices.rows(), _choices.count(), picked, this, _choices.checked());
  }
}

void RemoteRadioScreen::picked(void* ctx, int row) {
  RemoteRadioScreen* self = (RemoteRadioScreen*)ctx;
  switch (self->_picking) {
    case RadioField::Preset:
      if (row < self->_choices.count() - 1)
        self->_radio.setModem(PRESETS[row].freq, PRESETS[row].bw, PRESETS[row].sf, PRESETS[row].cr);
      break;
    case RadioField::Bw: self->_radio.setBandwidth(RADIO_BW_OPTS[row]); break;
    case RadioField::Sf: self->_radio.setSf(RADIO_SF_MIN + row); break;
    case RadioField::Cr: self->_radio.setCr(RADIO_CR_MIN + row); break;
    default: break;
  }
  self->fill();
}

bool RemoteRadioScreen::freqDone(void* ctx, const char* text) {
  float mhz;
  if (!parseMhz(text, mhz)) return false;
  ((RemoteRadioScreen*)ctx)->_radio.setFrequency(mhz);
  return true;
}

bool RemoteRadioScreen::txDone(void* ctx, const char* text) {
  int dbm;
  if (!parseDbm(text, dbm)) return false;
  ((RemoteRadioScreen*)ctx)->_radio.setTxPower(dbm);
  return true;
}

void RemoteRadioScreen::tick() {
  _radio.poll(lv_tick_get());
  if (_radio.phase() == _shown || touching()) return;
  bool saved = _shown == RemoteRadio::Phase::Saving;
  fill();
  if (!saved || _shown != RemoteRadio::Phase::Ready) return;
  if (_radio.saveFailed()) _nav->toast("Not saved");
  else if (_radio.needsReboot())
    _nav->confirm("Reboot repeater?", "The new radio settings start after a reboot.", "Reboot", rebootConfirmed, this);
  else _nav->toast("Saved");
}

void RemoteRadioScreen::rebootConfirmed(void* ctx) {
  RemoteRadioScreen* self = (RemoteRadioScreen*)ctx;
  self->_nav->toast(self->_svc->sendCliCommand(self->_pub, "reboot") ? "Rebooting" : "Not sent");
}

void RemoteAclScreen::request() { _acl.begin(_svc, _pub, lv_tick_get()); }

lv_obj_t* RemoteAclScreen::build(Nav* nav) {
  openPage(nav, "Access control", Icon::Shield);
  action(Icon::Plus, Add);
  fill();
  watch(POLL_MS);
  return _screen;
}

void RemoteAclScreen::fill() {
  _shown = _acl.phase();
  loading(_shown != RemoteAcl::Phase::Ready);
  if (_shown != RemoteAcl::Phase::Ready) return;
  lv_obj_clean(_list);
  const AccessListView& l = _acl.list();
  setEmptyText(_empty, l.count > 0 ? "" : l.valid ? "Nobody has access yet" : NO_REPLY);
  char hex[13], own[13] = "";
  if (_app != nullptr) _app->selfPublicKeyHex(own, sizeof(own), 6);
  for (int i = 0; i < l.count; i++) {
    const AclEntry& e = l.entries[i];
    aclKeyHex(e.pubkey, hex);
    ContactView v = {};
    bool known = findContact(_svc, e.pubkey, sizeof(e.pubkey), v);
    bool self = strcasecmp(hex, own) == 0;
    if (!known) {
      v.name = self ? _app->nodeName() : hex;
      v.type = 0;
    }
    int level = aclLevelOf(e.perms);
    lv_obj_t* r = contactRow(_list);
    lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
    fillContactRow(r, v, self ? "This device" : known ? hex : "Not in contacts", level >= 0 ? ACL_LEVEL_LABELS[level] : "Guest");
    onTap(r, i);
  }
}

void RemoteAclScreen::pickLevel(int current) {
  int n = current == -2 ? ACL_LEVEL_COUNT - 1 : ACL_LEVEL_COUNT;   // nothing to remove yet
  _nav->openSheet(ACL_LEVEL_LABELS, n, levelPicked, this, current);
}

void RemoteAclScreen::tapped(int id) {
  if (_acl.phase() != RemoteAcl::Phase::Ready) return;
  if (id == Add) {
    _nav->openContactPicker("Give access", ContactKind::Chat, userPicked, this);
    return;
  }
  const AclEntry& e = _acl.list().entries[id];
  memcpy(_user, e.pubkey, sizeof(_user));
  pickLevel(aclLevelOf(e.perms));
}

void RemoteAclScreen::userPicked(void* ctx, const ContactView& v) {
  RemoteAclScreen* self = (RemoteAclScreen*)ctx;
  memcpy(self->_user, v.pubKey, sizeof(self->_user));
  self->_nav->back();
  self->pickLevel(-2);
}

void RemoteAclScreen::levelPicked(void* ctx, int row) {
  RemoteAclScreen* self = (RemoteAclScreen*)ctx;
  self->_acl.setPerms(self->_user, aclLevelPerms(row), lv_tick_get());
}

void RemoteAclScreen::tick() {
  _acl.poll(lv_tick_get());
  if (_acl.phase() == _shown || touching()) return;
  fill();
  if (_shown == RemoteAcl::Phase::Ready && _acl.error()[0] != '\0' && _acl.list().valid) _nav->toast(_acl.error());
}

void RemoteRegionsScreen::request() { _regions.begin(_svc, _pub, lv_tick_get()); }

lv_obj_t* RemoteRegionsScreen::build(Nav* nav) {
  openPage(nav, "Regions", Icon::Map);
  action(Icon::Plus, Add);
  _save = headerButton(_header, Icon::Check, nullptr, nullptr);
  lv_obj_remove_state(_save, LV_STATE_DISABLED);
  onTap(_save, Save);
  fill();
  watch(POLL_MS);
  return _screen;
}

void RemoteRegionsScreen::fill() {
  _shown = _regions.phase();
  bool ready = _shown == RemoteRegions::Phase::Ready;
  loading(!ready);
  if (ready && _regions.unsaved()) lv_obj_remove_flag(_save, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(_save, LV_OBJ_FLAG_HIDDEN);
  if (!ready) return;
  lv_obj_clean(_list);
  int n = _regions.count();
  setEmptyText(_empty, n > 0 ? "" : _regions.error()[0] != '\0' ? NO_REPLY : "No regions yet");
  for (int i = 0; i < n; i++) setText(rowValue(row(_list, _regions.name(i), i)), _regions.allowed(i) ? "Allowed" : "Denied");
}

void RemoteRegionsScreen::tapped(int id) {
  if (_regions.phase() != RemoteRegions::Phase::Ready) return;
  if (id == Save) {
    _regions.save(lv_tick_get());
  } else if (id == Add) {
    _nav->openTextEntry("Region name", "", RemoteRegions::NAME_CAP - 1, named, this);
  } else {
    _picked = id;
    _rows[0] = _regions.allowed(id) ? "Deny flooding" : "Allow flooding";
    _rows[1] = "Remove";
    _nav->openSheet(_rows, 2, actionPicked, this);
  }
}

void RemoteRegionsScreen::actionPicked(void* ctx, int row) {
  RemoteRegionsScreen* self = (RemoteRegionsScreen*)ctx;
  if (row == 0) self->_regions.toggle(self->_picked, lv_tick_get());
  else self->_regions.remove(self->_regions.name(self->_picked), lv_tick_get());
}

bool RemoteRegionsScreen::named(void* ctx, const char* text) {
  if (text[0] != '\0') ((RemoteRegionsScreen*)ctx)->_regions.add(text, lv_tick_get());
  return true;
}

void RemoteRegionsScreen::tick() {
  _regions.poll(lv_tick_get());
  bool saved = _regions.takeSaved();
  if (saved) _nav->toast(_regions.error()[0] != '\0' ? _regions.error() : "Saved");
  if (_regions.phase() == _shown || touching()) return;
  fill();
  if (!saved && _shown == RemoteRegions::Phase::Ready && _regions.error()[0] != '\0' && _regions.count() > 0)
    _nav->toast(_regions.error());
}

void RemoteIdentityScreen::request() {
  _cmd = RemoteCommand();
  _key[0] = _newPub[0] = '\0';
}

lv_obj_t* RemoteIdentityScreen::build(Nav* nav) {
  openPage(nav, "Change identity", Icon::Fingerprint);
  fill();
  // Back from the seed entry with a key made: only the go-ahead is missing.
  if (_key[0] != '\0' && !_cmd.busy()) ask();
  return _screen;
}

void RemoteIdentityScreen::fill() {
  lv_obj_clean(_list);
  loading(_cmd.busy());
  if (_cmd.busy()) return;
  if (_newPub[0] != '\0') {
    infoRow(_list, "New key", _newPub);
    infoRow(_list, "Next", "It reboots now. Add it again once you hear its advert.");
    return;
  }
  row(_list, "New random key", Random);
  row(_list, "Key from a seed", Seed, true);
}

void RemoteIdentityScreen::ask() {
  _nav->confirm("Replace its key?", "The repeater reboots as a new node and has to be added again.", "Replace",
                confirmed, this);
}

void RemoteIdentityScreen::tapped(int id) {
  if (id == Seed) {
    _nav->openTextEntry("Seed (64 hex digits)", "", SEED_HEX, seedEntered, this);
    return;
  }
  if (_svc->makeIdentityHex(nullptr, _key, sizeof(_key))) ask();
  else _nav->toast("No key made");
}

bool RemoteIdentityScreen::seedEntered(void* ctx, const char* text) {
  RemoteIdentityScreen* self = (RemoteIdentityScreen*)ctx;
  // An empty seed would mean a random one.
  if (text[0] != '\0' && self->_svc->makeIdentityHex(text, self->_key, sizeof(self->_key))) return true;
  self->_key[0] = '\0';
  self->_nav->toast("The seed is 64 hex digits");
  return false;
}

void RemoteIdentityScreen::confirmed(void* ctx) {
  RemoteIdentityScreen* self = (RemoteIdentityScreen*)ctx;
  char cmd[16 + sizeof(self->_key)];
  snprintf(cmd, sizeof(cmd), "set prv.key %s", self->_key);
  memset(self->_key, 0, sizeof(self->_key));
  self->_cmd.send(self->_svc, self->_pub, cmd, lv_tick_get());
  memset(cmd, 0, sizeof(cmd));
  self->fill();
  self->watch(POLL_MS);
}

void RemoteIdentityScreen::tick() {
  static const char NEW_KEY[] = "New pubkey: ";
  RemoteCommand::State st = _cmd.poll(lv_tick_get());
  if (st == RemoteCommand::State::Waiting) return;
  unwatch();
  if (st == RemoteCommand::State::Replied && strncmp(_cmd.reply(), "OK", 2) == 0) {
    const char* at = strstr(_cmd.reply(), NEW_KEY);
    copyStr(_newPub, sizeof(_newPub), at != nullptr ? at + sizeof(NEW_KEY) - 1 : "Set");
    _svc->sendCliCommand(_pub, "reboot");
  } else {
    _nav->toast(st == RemoteCommand::State::NoReply ? "No reply" : "Key not changed");
  }
  fill();
}

void RemoteNeighborsScreen::request() { _cmd.send(_svc, _pub, "neighbors", lv_tick_get()); }

lv_obj_t* RemoteNeighborsScreen::build(Nav* nav) {
  openPage(nav, "Neighbors", Icon::Waypoints);
  loading(true);
  watch(POLL_MS);
  return _screen;
}

void RemoteNeighborsScreen::tick() {
  RemoteCommand::State st = _cmd.poll(lv_tick_get());
  if (st == RemoteCommand::State::Waiting) return;
  unwatch();
  loading(false);
  if (st == RemoteCommand::State::Replied) fill(_cmd.reply());
  else setEmptyText(_empty, NO_REPLY);
}

void RemoteNeighborsScreen::fill(const char* reply) {
  int n = parseNeighbors(reply, _found, REMOTE_NEIGHBORS_MAX);
  setEmptyText(_empty, n == 0 ? "No zero-hop repeaters heard" : "");
  for (int i = 0; i < n; i++) {
    const RemoteNeighbor& r = _found[i];
    char hex[9], age[12], detail[24], snr[16];
    ContactView v = {};
    if (!findContact(_svc, r.key, sizeof(r.key), v)) {
      snprintf(hex, sizeof(hex), "%02X%02X%02X%02X", r.key[0], r.key[1], r.key[2], r.key[3]);
      v.name = hex;
      v.type = (uint8_t)ContactKind::Repeater;
    }
    contactFormatAge(r.secsAgo, age, sizeof(age));
    snprintf(detail, sizeof(detail), "Heard %s ago", age);
    snprintf(snr, sizeof(snr), "%.1f dB", r.snrX4 / 4.0);
    lv_obj_t* row = contactRow(_list);
    lv_obj_set_size(row, LV_PCT(100), theme::ROW_H);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_CLICKABLE);
    fillContactRow(row, v, detail, snr);
  }
}

}  // namespace touch
}  // namespace mishmesh

#endif
