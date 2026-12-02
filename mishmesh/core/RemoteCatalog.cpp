#include <mishmesh/core/RemoteCatalog.h>
#include <stdio.h>
#include <stdlib.h>

namespace mishmesh {

using F = SettingFieldDef;

static const F PUBLIC_INFO[] = {
  {"Name",       "get name",       "set name", F::Text, 0, 0},
  {"Public key", "get public.key", nullptr,    F::ReadOnly, 0, 0, nullptr, true},
  {"Role",       "get role",       nullptr,    F::ReadOnly, 0, 0},
};
static const F OWNER[] = {
  {"Owner info", "get owner.info", "set owner.info", F::Text, 0, 0},
};
static const F POSITION[] = {
  {"Latitude",  "get lat", "set lat", F::Float, 0, 0},
  {"Longitude", "get lon", "set lon", F::Float, 0, 0},
};
static const F ADVERT[] = {
  {"Zero-hop min", "get advert.interval",       "set advert.interval",       F::Number, 60, 240},
  {"Flood hr",     "get flood.advert.interval", "set flood.advert.interval", F::Number, 3, 168},
};
static const F REPEAT[] = {
  {"Repeat mode", "get repeat", "set repeat", F::Toggle, 0, 0},
};
static const F PASSWORDS[] = {
  {"Admin pass", nullptr, "password",           F::Text, 0, 0, "password now:"},
  {"Guest pass", nullptr, "set guest.password", F::Text, 0, 0},
};
static const F VERSION[] = {
  {"Version", "ver", nullptr, F::ReadOnly, 0, 0},
};

static const RemoteSection SECTIONS[] = {
  {"Public info",     RemoteSection::Fields, PUBLIC_INFO, 3},
  {"Radio",           RemoteSection::Radio, nullptr, 0},
  {"Owner info",      RemoteSection::Fields, OWNER, 1},
  {"Position",        RemoteSection::Fields, POSITION, 2},
  {"Advert",          RemoteSection::Fields, ADVERT, 2},
  {"Repeat mode",     RemoteSection::Fields, REPEAT, 1},
  {"Passwords",       RemoteSection::Fields, PASSWORDS, 2},
  {"Access control",  RemoteSection::AccessControl, nullptr, 0},
  {"Change identity", RemoteSection::Identity, nullptr, 0},
  {"Regions",         RemoteSection::Regions, nullptr, 0},
  {"Telemetry",       RemoteSection::Telemetry, nullptr, 0},
  {"Neighbors",       RemoteSection::Neighbors, nullptr, 0},
  {"Version",         RemoteSection::Fields, VERSION, 1},
  {"Actions",         RemoteSection::Actions, nullptr, 0},
};

int remoteSectionCount() { return (int)(sizeof(SECTIONS) / sizeof(SECTIONS[0])); }

const RemoteSection& remoteSection(int i) {
  return SECTIONS[i >= 0 && i < remoteSectionCount() ? i : 0];
}

void clampRemoteValue(const SettingFieldDef& f, char* value, int cap) {
  if (f.kind != SettingFieldDef::Number || f.minVal == f.maxVal) return;
  long v = atol(value);
  if (v < f.minVal) v = f.minVal;
  if (v > f.maxVal) v = f.maxVal;
  snprintf(value, cap, "%ld", v);
}

}  // namespace mishmesh
