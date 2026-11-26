#pragma once

#include <stdint.h>
#include <stdio.h>
#include <mishmesh/core/ContactLogic.h>      // contactTypeName, contactFormatAge
#include <mishmesh/text/Fonts.h>             // Icon

namespace mishmesh {

// Per-row type glyph (User/Radio/Comment/Chip).
inline uint16_t kindIcon(ContactKind k) {
  switch (k) {
    case ContactKind::Chat:     return (uint16_t)Icon::User;
    case ContactKind::Repeater: return (uint16_t)Icon::Radio;
    case ContactKind::Room:     return (uint16_t)Icon::Comment;
    default:                    return (uint16_t)Icon::Chip;
  }
}

// Row label: repeaters get a 2-hex key prefix (they often share generic names);
// everything else is just the name.
inline const char* contactLabel(const ContactView& v, char* buf, int n) {
  if (v.type == (uint8_t)ContactKind::Repeater && v.pubKey) {
    snprintf(buf, n, "%02X %s", v.pubKey[0], v.name);
    return buf;
  }
  return v.name;
}

}  // namespace mishmesh
