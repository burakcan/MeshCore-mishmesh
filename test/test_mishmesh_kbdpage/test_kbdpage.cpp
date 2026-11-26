#include <gtest/gtest.h>
#include <cstring>
#include <set>
#include <vector>
#include <string>
#include <mishmesh/text/KeyboardLayouts.h>
#include <mishmesh/text/TouchKeymaps.h>

using namespace mishmesh;

namespace {
// Keys of one row, split on spaces.
std::vector<std::string> keys(const char* row) {
  std::vector<std::string> out;
  std::string cur;
  for (const char* p = row; ; p++) {
    if (*p == ' ' || *p == '\0') {
      if (!cur.empty()) out.push_back(cur);
      cur.clear();
      if (*p == '\0') break;
    } else {
      cur += *p;
    }
  }
  return out;
}

std::vector<std::string> letters(const char* cell) {
  std::vector<std::string> out;
  for (const char* p = cell; *p;) {
    int len = ((uint8_t)*p >= 0xF0) ? 4 : ((uint8_t)*p >= 0xE0) ? 3 : ((uint8_t)*p >= 0xC0) ? 2 : 1;
    out.push_back(std::string(p, len));
    p += len;
  }
  return out;
}
}  // namespace

TEST(TouchKeymaps, EveryLayoutHasOne) {
  for (int i = 0; i < kbdLayoutCount(); i++)
    EXPECT_STREQ(kbdLayoutAt(i).code, touchKeymap(kbdLayoutAt(i).code).code);
}

TEST(TouchKeymaps, RowsFitTheScreen) {
  for (int i = 0; i < kbdLayoutCount(); i++) {
    const TouchKeymap& k = touchKeymap(kbdLayoutAt(i).code);
    for (int r = 0; r < 3; r++) {
      EXPECT_LE(keys(k.lower[r]).size(), 12u) << k.code;
      EXPECT_EQ(keys(k.lower[r]).size(), keys(k.upper[r]).size()) << k.code;
    }
    // Shift and backspace share the third row.
    EXPECT_LE(keys(k.lower[2]).size(), 10u) << k.code;
  }
}

// Whatever mono's keypad can type, the touch keyboard can too.
TEST(TouchKeymaps, EveryLetterIsReachable) {
  for (int i = 0; i < kbdLayoutCount(); i++) {
    const KbdLayout& l = kbdLayoutAt(i);
    const TouchKeymap& k = touchKeymap(l.code);
    for (int up = 0; up < 2; up++) {
      std::set<std::string> reach;
      for (int r = 0; r < 3; r++)
        for (const std::string& key : keys(up ? k.upper[r] : k.lower[r])) {
          reach.insert(key);
          char v[64];
          if (touchKeyVariants(k, up, key.c_str(), v, sizeof(v)))
            for (const std::string& x : letters(v)) reach.insert(x);
        }
      const char* const* cells = up ? l.upper : l.lower;
      for (int c = 1; c < 9; c++)
        for (const std::string& x : letters(cells[c]))
          EXPECT_TRUE(reach.count(x)) << l.code << (up ? " upper " : " lower ") << x;
    }
  }
}

namespace {
uint32_t decode(const std::string& s) {
  const uint8_t* p = (const uint8_t*)s.c_str();
  if (p[0] < 0x80) return p[0];
  if (p[0] < 0xE0) return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
  return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
}
}  // namespace

// Every key and variant is a letter the touch UI's fonts can draw.
TEST(TouchKeymaps, EveryLetterIsInTheTouchFont) {
  for (int i = 0; i < kbdLayoutCount(); i++) {
    const TouchKeymap& k = touchKeymap(kbdLayoutAt(i).code);
    for (int up = 0; up < 2; up++)
      for (int r = 0; r < 3; r++)
        for (const std::string& key : keys(up ? k.upper[r] : k.lower[r])) {
          std::vector<std::string> all = {key};
          char v[64];
          if (touchKeyVariants(k, up, key.c_str(), v, sizeof(v)))
            for (const std::string& x : letters(v)) all.push_back(x);
          for (const std::string& x : all) {
            uint32_t cp = decode(x);
            bool covered = cp < 0x7F || (cp >= 0xA0 && cp <= 0x17F) || (cp >= 0x400 && cp <= 0x45F) || cp == 0x490 ||
                           cp == 0x491;
            EXPECT_TRUE(covered) << k.code << " U+" << std::hex << cp;
          }
        }
  }
}

TEST(TouchKeymaps, VariantsLookup) {
  const TouchKeymap& fr = touchKeymap("FR");
  char v[32];
  ASSERT_TRUE(touchKeyVariants(fr, false, "e", v, sizeof(v)));
  EXPECT_EQ(std::string("\xC3\xA9\xC3\xA8\xC3\xAA\xC3\xAB"), v);
  EXPECT_FALSE(touchKeyVariants(fr, false, "q", v, sizeof(v)));
  EXPECT_STREQ("EN", touchKeymap("XX").code);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
