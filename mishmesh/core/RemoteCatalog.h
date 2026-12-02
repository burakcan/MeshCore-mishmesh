#pragma once

#include <mishmesh/core/RemoteSettings.h>

namespace mishmesh {

// What a logged-in repeater can be asked to show or change, in the order both
// UIs list it. Fields entries are edited through RemoteSettingsEngine; the
// others have a screen of their own.
struct RemoteSection {
  enum Kind : uint8_t { Fields, Radio, AccessControl, Identity, Regions, Telemetry, Neighbors, Actions };
  const char* label;
  Kind kind;
  const SettingFieldDef* fields;
  int fieldCount;
};

static const int REMOTE_FIELDS_MAX = 4;      // most fields in one section
static const int REMOTE_VALUE_CAP = 132;     // owner.info (120) and a public key (64 hex) both fit

int remoteSectionCount();
const RemoteSection& remoteSection(int i);

// Holds a Number field inside its bounds, in place; other kinds are left as typed.
void clampRemoteValue(const SettingFieldDef& f, char* value, int cap);

}  // namespace mishmesh
