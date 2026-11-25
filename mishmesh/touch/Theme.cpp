#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"

extern "C" {
extern const lv_font_t inter_caption, inter_small, inter_body, inter_body_strong,
    inter_title, inter_display, inter_badge, lucide_14, lucide_16, lucide_18;
}

namespace mishmesh {
namespace touch {
namespace theme {

static Scheme s_scheme = Scheme::Dark;

// Indexed by Token.
static const uint32_t DARK[] = {0x0B0F1A, 0x151B29, 0x202838, 0xE8ECF5, 0x8A93A8, 0x6EA8FE, 0x0B0F1A};
static const uint32_t LIGHT[] = {0xF3F0EB, 0xFFFFFF, 0xE7E1D8, 0x1B1A18, 0x6A655E, 0x2563EB, 0xFFFFFF};

static const char* const ICONS[] = {
  "\xEE\x84\x9A",   // Chat
  "\xEE\x86\x9F",   // User
  "\xEE\x84\x95",   // Pin
  "\xEE\x84\x85",   // Grid
  "\xEE\x81\xB2",   // Back
  "\xEE\x81\xB3",   // Forward
  "\xEE\x85\x81",   // Plus
  "\xEE\x81\xA0",   // Bluetooth
  "\xEE\x86\xB8",   // BluetoothConnected
  "\xEE\x81\x99",   // BatteryFull
  "\xEE\x81\x9B",   // BatteryMedium
  "\xEE\x81\x9A",   // BatteryLow
  "\xEE\x81\x97",   // BatteryEmpty
  "\xEE\x91\x8C",   // Satellite
  "\xEE\x81\x9E",   // Muted
  "\xEE\x86\xB2",   // Close
  "\xEE\x80\xBA",   // Alarm
  "\xEE\x86\xA4",   // Users
};

static const uint8_t SPACE[] = {2, 4, 6, 8, 10, 12, 16};

void setScheme(Scheme s) { s_scheme = s; }
Scheme scheme() { return s_scheme; }

lv_color_t color(Token t) {
  const uint32_t* pal = s_scheme == Scheme::Dark ? DARK : LIGHT;
  return lv_color_hex(pal[(int)t]);
}

const lv_font_t* font(Type t) {
  switch (t) {
    case Type::Caption: return &inter_caption;
    case Type::Small: return &inter_small;
    case Type::Body: return &inter_body;
    case Type::BodyStrong: return &inter_body_strong;
    case Type::Title: return &inter_title;
    case Type::Display: return &inter_display;
    case Type::Badge: return &inter_badge;
  }
  return &inter_body;
}

const lv_font_t* iconFont(int px) {
  if (px == 14) return &lucide_14;
  if (px == 18) return &lucide_18;
  return &lucide_16;
}

const char* icon(Icon i) { return ICONS[(int)i]; }

int space(int step) {
  if (step < 0) step = 0;
  if (step > 6) step = 6;
  return SPACE[step];
}

int radius(Radius r) {
  switch (r) {
    case Radius::Button: return 10;
    case Radius::Card: return 12;
    case Radius::Pill: return LV_RADIUS_CIRCLE;
  }
  return 0;
}

}  // namespace theme
}  // namespace touch
}  // namespace mishmesh

#endif
