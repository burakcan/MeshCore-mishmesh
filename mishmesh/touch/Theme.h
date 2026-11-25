#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {
namespace theme {

// Values from docs/superpowers/specs/2026-11-25-touch-theme.md. Screens take
// every color, size and font from here, so a scheme is only a palette.
enum class Scheme : uint8_t { Dark, Light };
enum class Token : uint8_t { Bg, Surface, Line, Text, TextDim, Accent, OnAccent };
enum class Type : uint8_t { Caption, Small, Body, BodyStrong, Title, Display, Badge };
enum class Radius : uint8_t { Button, Card, Pill };
enum class Icon : uint8_t {
  Chat, User, Pin, Grid, Back, Forward, Plus, Bluetooth, BluetoothConnected,
  BatteryFull, BatteryMedium, BatteryLow, BatteryEmpty, Satellite, Muted, Close,
  Alarm, Users,
};

void setScheme(Scheme s);
Scheme scheme();

lv_color_t color(Token t);
const lv_font_t* font(Type t);
// Lucide glyphs at 14, 16 or 18 px; other sizes fall back to 16.
const lv_font_t* iconFont(int px);
const char* icon(Icon i);
// Steps 0..6 are 2, 4, 6, 8, 10, 12 and 16 px.
int space(int step);
int radius(Radius r);

// Sizes the theme fixes for every screen.
static const int STATUS_BAR_H = 16;
static const int HEADER_H = 36;
static const int ROW_H = 44;
static const int SIDE_PAD = 12;

}  // namespace theme
}  // namespace touch
}  // namespace mishmesh

#endif
