#pragma once

#ifdef MISHMESH_TOUCH_UI

#include <lvgl.h>

namespace mishmesh {
namespace touch {
namespace theme {

// The touch UI's design system, values from
// docs/superpowers/specs/2026-11-25-touch-theme.md. Every look is one of the
// shared styles below, attached by the components in Ui.h; screens compose
// components and never style objects themselves, so a scheme is only a
// palette and no object carries its own copy of a style.
enum class Scheme : uint8_t { Dark, Light };
// Danger marks what destroys data (delete, clear, remove).
// Calm is the second accent, for rest (a Pomodoro break) next to Accent's work.
// OnImage and OnImageDim are text over the shaded wallpaper (Home, the lock,
// the status bar there); Glass is the fill of a card on it. The OnImageDark
// pair and GlassLight stand in for them where the picture is bright.
enum class Token : uint8_t {
  Bg, Surface, Line, Text, TextDim, Accent, OnAccent, Danger, OnDanger, Calm, OnImage, OnImageDim, Glass,
  OnImageDark, OnImageDarkDim, GlassLight
};
// Display and Numeral carry digits, ':', '.' and space only.
enum class Type : uint8_t { Caption, Small, Body, BodyStrong, Title, Display, Badge, Numeral };
enum class Radius : uint8_t { Button, Card, Pill };
enum class Icon : uint8_t {
  Chat, User, Pin, Grid, Back, Forward, Plus, Bluetooth, BluetoothConnected,
  BatteryFull, BatteryMedium, BatteryLow, BatteryEmpty, Satellite, Muted, Close,
  Alarm, Users, Repeater, Timer, Pomodoro, Stopwatch, VolumeOff, Radio, Clock, Activity,
  Gamepad, Settings, Info, ChevronDown, Zap, Send, Globe, Backspace, Shift, Check, Sun, Moon, Volume, Star, Search, Cpu, UserPlus, Radar, Enter,
  Wifi, WifiHigh, WifiLow, WifiZero, WifiOff, Lock, Refresh,
  Play, Pause, Flag, Reset, Bell, Sliders,
  Terminal, IdCard, Shield, Key, Fingerprint, Waypoints, Map, Tag, Power, Repeat, Megaphone, Thermometer,
  CircleCheck,
};

// Surfaces. Pressed* are for LV_STATE_PRESSED: one for things on the screen
// background, one for things on a card or button.
// Plain resets LVGL's bare-object look (white fill, border, padding) for
// layout containers.
enum class Style : uint8_t {
  Plain, Screen, Card, Button, AccentButton, Pill, Avatar, ListRow, PressedOnBg, PressedOnSurface,
  Scrollbar, Scrim, BubbleIn, BubbleOut, Field, Keyboard, Key, KeyControl, Cursor, SwitchTrack, SwitchOn, SwitchKnob, SwitchKnobOn, Chip, ChipOn, BarTop, BarBottom, Inset, ScrollbarScrolled, DangerButton, SliderKnob,
  Ring, RingOn, RingCalm, Wheel, WheelSelected, CalmFill,
  // A panel in the phase color, and ink (OnAccent) for what sits on it.
  PanelFocus, PanelRest, PanelInk,
  // Launcher icon shapes (rounded square, 64 and 48 px); the color comes from appColorStyle.
  // AppIconPressed goes on the pressable that holds one, for LV_STATE_PRESSED.
  AppIcon, DockIcon, AppIconPressed,
  // See-through cards on the wallpaper, at rest and pressed.
  Glass, GlassPressed, GlassLight, GlassLightPressed,
  // A picker's thumbnail, and the ring around the current one.
  Thumb, ThumbOn,
};

// Builds the shared styles and installs them as the display's LVGL theme;
// call once after the display exists.
void begin(lv_display_t* disp);
// Restyles everything already on screen.
void setScheme(Scheme s);
Scheme scheme();

lv_style_t* style(Style s);
lv_style_t* textStyle(Type t);
lv_style_t* colorStyle(Token t);
// Lucide at 14, 16, 18, 24 or 32 px; other sizes get 16. The 32 px atlas
// holds only the app icons (see apps::icon), nothing else renders at 32.
lv_style_t* iconStyle(int px);
// Fill and ink of app index 0..7 (apps::App order). Identical in both
// schemes: an app keeps its color, only the chrome around it changes.
lv_style_t* appColorStyle(int app);
// The ink alone, for a glyph on the fill: a label takes the theme's text
// color for itself, so it does not inherit the ink from appColorStyle.
lv_style_t* appInkStyle(int app);
// A 2048 tile holding 2^exp (fill and ink): cool for small values, warming
// toward 2048. Exponents past the palette share its last entry.
lv_style_t* tileStyle(int exp);

lv_color_t color(Token t);
// How much Surface covers the blurred wallpaper behind a sheet (frosted
// glass); a lighter or heavier glass is a theme's call.
lv_opa_t frostOpa();
const lv_font_t* font(Type t);
// Lucide glyphs at 14, 16, 18, 24 or 32 px (32 is the app icons only); other
// sizes fall back to 16.
const lv_font_t* iconFont(int px);
// Type t that draws Lucide glyphs at px through its fallback, centered on
// its line: for widgets with one font for text and icons (button matrix keys).
// Up to four such pairs; past that, t's plain font.
const lv_font_t* textWithIcons(Type t, int px);
const char* icon(Icon i);
// Steps 0..6 are 2, 4, 6, 8, 10, 12 and 16 px.
int space(int step);
int radius(Radius r);

// Sizes the theme fixes for every screen.
static const int STATUS_BAR_H = 16;
static const int HEADER_H = 32;
static const int ROW_H = 44;
static const int SIDE_PAD = 12;

}  // namespace theme
}  // namespace touch
}  // namespace mishmesh

#endif
