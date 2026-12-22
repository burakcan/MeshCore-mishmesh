#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include "emoji/Emoji.h"
#include <mishmesh/core/UiPrefs.h>

extern "C" {
extern const lv_font_t inter_caption, inter_small, inter_body, inter_body_strong,
    inter_title, inter_display, inter_badge, inter_numeral, lucide_14, lucide_16, lucide_18, lucide_24, lucide_32;
}

namespace mishmesh {
namespace touch {
namespace theme {

static Scheme s_scheme = Scheme::Dark;

// Indexed by Token.
// The on-image tokens follow the picture, not the scheme, so they are the
// same in both.
static const uint32_t DARK[] = {0x0B0F1A, 0x151B29, 0x202838, 0xE8ECF5, 0x8A93A8, 0x6EA8FE, 0x0B0F1A,
                                0xF87171, 0x0B0F1A, 0x5FD3A6, 0xF4F6FA, 0xC3CAD8, 0x05070C,
                                0x11141B, 0x3A4150, 0xF4F6FA};
static const uint32_t LIGHT[] = {0xF3F0EB, 0xFFFFFF, 0xE7E1D8, 0x1B1A18, 0x6A655E, 0x2563EB, 0xFFFFFF,
                                 0xDC2626, 0xFFFFFF, 0x0B7A54, 0xF4F6FA, 0xC3CAD8, 0x05070C,
                                 0x11141B, 0x3A4150, 0xF4F6FA};
// Frosted glass strength, by Scheme: white needs more to read as a surface.
static const uint8_t FROST_OPA[] = {140, 166};
// A Glass card over the wallpaper, at rest and pressed, by Scheme.
static const uint8_t GLASS_OPA[] = {110, 110};
static const uint8_t GLASS_PRESSED_OPA[] = {170, 170};

// 2048 tiles 2..4096, fill then ink. Only the two smallest follow the scheme;
// from 8 up the fill is saturated enough to carry white ink on either.
static const int TILE_STYLES = 12;
static const uint32_t TILE_DARK_LOW[][2] = {{0x26324A, 0xE8ECF5}, {0x2F4466, 0xE8ECF5}};
static const uint32_t TILE_LIGHT_LOW[][2] = {{0xE4E9F2, 0x1B1A18}, {0xCBD8EE, 0x1B1A18}};
static const uint32_t TILE_HIGH[][2] = {
  {0x2F7FD8, 0xFFFFFF}, {0x1696A8, 0xFFFFFF}, {0x169C78, 0xFFFFFF}, {0x58A83A, 0xFFFFFF},
  {0xD9A21B, 0x1B1A18}, {0xE5811F, 0xFFFFFF}, {0xE25A2B, 0xFFFFFF}, {0xD63A44, 0xFFFFFF},
  {0xC92E86, 0xFFFFFF}, {0x7D45D6, 0xFFFFFF},
};

// Indexed by apps::App: fill then ink.
static const int APP_COLORS = 8;
static_assert(APP_COLORS == UiPrefs::TOUCH_APP_COUNT, "one app color per apps::App");
static const uint32_t APP_PALETTE[APP_COLORS][2] = {
  {0x2F7FD8, 0xFFFFFF}, {0x169C78, 0xFFFFFF}, {0xE5811F, 0xFFFFFF}, {0x7D45D6, 0xFFFFFF},
  {0x1696A8, 0xFFFFFF}, {0xD9A21B, 0x1B1A18}, {0x5A6478, 0xFFFFFF}, {0xC92E86, 0xFFFFFF},
};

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
  "\xEE\x90\x89",   // Repeater (radio-tower)
  "\xEE\x8A\x96",   // Timer (hourglass)
  "\xEE\x87\xA0",   // Pomodoro (timer)
  "\xEE\x86\xAD",   // Stopwatch (watch)
  "\xEE\x86\xAC",   // VolumeOff (volume-x)
  "\xEE\x85\x86",   // Radio
  "\xEE\x82\x8B",   // Clock
  "\xEE\x80\xB8",   // Activity
  "\xEE\x83\xA2",   // Gamepad (gamepad-2)
  "\xEE\x85\x98",   // Settings
  "\xEE\x83\xBE",   // Info
  "\xEE\x81\xB1",   // ChevronDown (chevron-down)
  "\xEE\x86\xB4",   // Zap
  "\xEE\x85\x96",   // Send
  "\xEE\x83\xAB",   // Globe
  "\xEE\x82\xB2",   // Backspace (delete)
  "\xEE\x87\xA4",   // Shift (arrow-big-up)
  "\xEE\x81\xB0",   // Check
  "\xEE\x85\xBC",   // Sun
  "\xEE\x84\xA2",   // Moon
  "\xEE\x86\xAB",   // Volume (volume-2)
  "\xEE\x85\xBA",   // Star
  "\xEE\x85\x95",   // Search
  "\xEE\x82\xAD",   // Cpu
  "\xEE\x86\xA2",   // UserPlus (user-plus)
  "\xEE\x92\x9C",   // Radar
  "\xEE\x82\xA5",   // Enter (corner-down-left)
  "\xEE\x86\xAE",   // wifi
  "\xEE\x97\xBC",   // wifi-high
  "\xEE\x97\xBD",   // wifi-low
  "\xEE\x97\xBE",   // wifi-zero
  "\xEE\x86\xAF",   // wifi-off
  "\xEE\x84\x8F",   // lock
  "\xEE\x85\x89",   // refresh-cw
  "\xEE\x85\x80",   // play
  "\xEE\x84\xB2",   // pause
  "\xEE\x83\x96",   // flag
  "\xEE\x85\x8C",   // rotate-ccw
  "\xEE\x81\x9D",   // bell
  "\xEE\x8A\x9A",   // sliders-horizontal
  "\xEE\x88\x8A",   // Terminal
  "\xEE\x98\x9C",   // IdCard
  "\xEE\x85\x9C",   // Shield
  "\xEE\x92\xA8",   // Key
  "\xEE\x8B\x8B",   // Fingerprint
  "\xEE\x95\x87",   // Waypoints
  "\xEE\x84\x94",   // Map
  "\xEE\x86\x83",   // Tag
  "\xEE\x85\x84",   // Power
  "\xEE\x85\x8A",   // Repeat
  "\xEE\x88\xB5",   // Megaphone
  "\xEE\x86\x86",   // Thermometer
  "\xEE\x88\xA6",   // CircleCheck
};

static const uint8_t SPACE[] = {2, 4, 6, 8, 10, 12, 16};

static const int STYLE_COUNT = (int)Style::ThumbOn + 1;
static const int TYPE_COUNT = (int)Type::Numeral + 1;
static const int TOKEN_COUNT = (int)Token::GlassLight + 1;
static lv_style_t s_styles[STYLE_COUNT];
static lv_style_t s_text[TYPE_COUNT];
static lv_style_t s_color[TOKEN_COUNT];
static lv_style_t s_icon[5];
static lv_style_t s_app[APP_COLORS];
static lv_style_t s_appInk[APP_COLORS];
static lv_style_t s_tile[TILE_STYLES];
static bool s_ready = false;
static lv_theme_t* s_theme = nullptr;

// Press feedback fades instead of flipping.
static const lv_style_prop_t PRESS_PROPS[] = {LV_STYLE_BG_COLOR, LV_STYLE_BG_OPA, LV_STYLE_PROP_INV};
static lv_style_transition_dsc_t s_pressFade;
static const uint32_t PRESS_FADE_MS = 80;

// radius < 0 leaves the radius to the object's other styles (pressed states).
static void surface(lv_style_t* st, Token bg, int radius, bool border) {
  lv_style_set_bg_opa(st, LV_OPA_COVER);
  lv_style_set_bg_color(st, color(bg));
  if (radius >= 0) lv_style_set_radius(st, radius);
  if (border) {
    lv_style_set_border_width(st, 1);
    lv_style_set_border_color(st, color(Token::Line));
  }
}

// Fills every style from the current scheme. Styles are reset first, so this
// runs both at start-up and on a scheme change.
static void buildSurfaces(lv_style_t* st) {
  lv_style_t* plain = &st[(int)Style::Plain];
  lv_style_set_bg_opa(plain, LV_OPA_TRANSP);
  lv_style_set_border_width(plain, 0);
  lv_style_set_radius(plain, 0);
  lv_style_set_pad_all(plain, 0);
  lv_style_set_pad_gap(plain, 0);
  surface(&st[(int)Style::Screen], Token::Bg, -1, false);
  surface(&st[(int)Style::Card], Token::Surface, radius(Radius::Card), true);
  surface(&st[(int)Style::Button], Token::Surface, radius(Radius::Button), true);
  surface(&st[(int)Style::AccentButton], Token::Accent, radius(Radius::Button), false);
  lv_style_set_border_width(&st[(int)Style::AccentButton], 0);
  surface(&st[(int)Style::Pill], Token::Accent, radius(Radius::Pill), false);
  lv_style_set_pad_hor(&st[(int)Style::Pill], space(1));
  surface(&st[(int)Style::Avatar], Token::Surface, radius(Radius::Pill), true);
  lv_style_t* row = &st[(int)Style::ListRow];
  lv_style_set_pad_hor(row, space(2));
  lv_style_set_pad_column(row, space(4));
  lv_style_set_border_side(row, LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(row, 1);
  lv_style_set_border_color(row, color(Token::Line));
  surface(&st[(int)Style::PressedOnBg], Token::Surface, -1, false);
  surface(&st[(int)Style::PressedOnSurface], Token::Line, -1, false);
  // Faint at rest, full while scrolling. No fade between: each step of one
  // redraws the whole list, just as it starts to move.
  surface(&st[(int)Style::Scrollbar], Token::TextDim, radius(Radius::Pill), false);
  lv_style_set_width(&st[(int)Style::Scrollbar], 3);
  lv_style_set_bg_opa(&st[(int)Style::Scrollbar], LV_OPA_40);
  lv_style_set_bg_opa(&st[(int)Style::ScrollbarScrolled], LV_OPA_COVER);
  surface(&st[(int)Style::Scrim], Token::Bg, -1, false);
  lv_style_set_bg_opa(&st[(int)Style::Scrim], LV_OPA_60);
  surface(&st[(int)Style::BubbleIn], Token::Surface, radius(Radius::Card), true);
  surface(&st[(int)Style::BubbleOut], Token::Accent, radius(Radius::Card), false);
  lv_style_set_text_color(&st[(int)Style::BubbleOut], color(Token::OnAccent));
}

static void buildInput(lv_style_t* st) {
  surface(&st[(int)Style::Field], Token::Surface, radius(Radius::Button), true);
  lv_style_set_pad_all(&st[(int)Style::Field], space(3));
  // The keyboard sits flush on the screen background; its keys are buttons.
  lv_style_t* kb = &st[(int)Style::Keyboard];
  surface(kb, Token::Bg, 0, false);
  lv_style_set_pad_all(kb, space(1));
  lv_style_set_pad_gap(kb, space(1));
  surface(&st[(int)Style::Key], Token::Surface, radius(Radius::Button), false);
  lv_style_set_text_color(&st[(int)Style::Key], color(Token::Text));
  surface(&st[(int)Style::KeyControl], Token::Line, radius(Radius::Button), false);
  lv_style_t* cur = &st[(int)Style::Cursor];
  lv_style_set_border_side(cur, LV_BORDER_SIDE_LEFT);
  lv_style_set_border_width(cur, 2);
  // LVGL puts the border before the insertion point, over the last letter.
  lv_style_set_pad_left(cur, -2);
  lv_style_set_border_color(cur, color(Token::Accent));
  lv_style_set_bg_opa(cur, LV_OPA_TRANSP);
  lv_style_set_anim_duration(cur, 500);   // blink
  surface(&st[(int)Style::SwitchTrack], Token::Line, radius(Radius::Pill), false);
  // lv_switch slides its knob over this; LVGL's default theme uses the same.
  lv_style_set_anim_duration(&st[(int)Style::SwitchTrack], 200);
  surface(&st[(int)Style::SwitchOn], Token::Accent, radius(Radius::Pill), false);
  surface(&st[(int)Style::SwitchKnob], Token::Text, radius(Radius::Pill), false);
  lv_style_set_pad_all(&st[(int)Style::SwitchKnob], -3);   // knob inset in the track
  surface(&st[(int)Style::SwitchKnobOn], Token::OnAccent, radius(Radius::Pill), false);
  // A slider's knob stands proud of its thin track.
  surface(&st[(int)Style::SliderKnob], Token::Text, radius(Radius::Pill), false);
  lv_style_set_pad_all(&st[(int)Style::SliderKnob], 6);
  surface(&st[(int)Style::Chip], Token::Surface, radius(Radius::Pill), true);
  lv_style_set_pad_hor(&st[(int)Style::Chip], space(4));
  surface(&st[(int)Style::ChipOn], Token::Accent, radius(Radius::Pill), false);
  lv_style_set_border_width(&st[(int)Style::ChipOn], 0);
  lv_style_set_text_color(&st[(int)Style::ChipOn], color(Token::OnAccent));
}

static void buildBars(lv_style_t* st) {
  // Header and bottom bars sit a shade off the screen, edged by a hairline.
  surface(&st[(int)Style::BarTop], Token::Surface, 0, false);
  lv_style_set_border_side(&st[(int)Style::BarTop], LV_BORDER_SIDE_BOTTOM);
  lv_style_set_border_width(&st[(int)Style::BarTop], 1);
  lv_style_set_border_color(&st[(int)Style::BarTop], color(Token::Line));
  surface(&st[(int)Style::BarBottom], Token::Surface, 0, false);
  lv_style_set_border_side(&st[(int)Style::BarBottom], LV_BORDER_SIDE_TOP);
  lv_style_set_border_width(&st[(int)Style::BarBottom], 1);
  lv_style_set_border_color(&st[(int)Style::BarBottom], color(Token::Line));
  surface(&st[(int)Style::DangerButton], Token::Danger, radius(Radius::Button), false);
  lv_style_set_border_width(&st[(int)Style::DangerButton], 0);
  // A control sitting on a bar: the screen color, cut into the bar.
  surface(&st[(int)Style::Inset], Token::Bg, radius(Radius::Button), true);
}

static void buildGauges(lv_style_t* st) {
  // Progress rings (lv_arc): a thin track with the indicator drawn over it.
  lv_style_t* ring = &st[(int)Style::Ring];
  lv_style_set_bg_opa(ring, LV_OPA_TRANSP);
  lv_style_set_arc_width(ring, 10);
  lv_style_set_arc_color(ring, color(Token::Line));
  lv_style_set_arc_rounded(ring, true);
  lv_style_set_arc_width(&st[(int)Style::RingOn], 10);
  lv_style_set_arc_color(&st[(int)Style::RingOn], color(Token::Accent));
  lv_style_set_arc_rounded(&st[(int)Style::RingOn], true);
  lv_style_set_arc_width(&st[(int)Style::RingCalm], 10);
  lv_style_set_arc_color(&st[(int)Style::RingCalm], color(Token::Calm));
  lv_style_set_arc_rounded(&st[(int)Style::RingCalm], true);
  // A wheel (lv_roller): dim rows around a lit band for the picked value.
  lv_style_t* wheel = &st[(int)Style::Wheel];
  lv_style_set_bg_opa(wheel, LV_OPA_TRANSP);
  lv_style_set_border_width(wheel, 0);
  lv_style_set_text_color(wheel, color(Token::TextDim));
  lv_style_set_text_line_space(wheel, 14);
  lv_style_set_text_align(wheel, LV_TEXT_ALIGN_CENTER);
  lv_style_set_anim_duration(wheel, 200);
  surface(&st[(int)Style::WheelSelected], Token::Surface, radius(Radius::Button), false);
  lv_style_set_text_color(&st[(int)Style::WheelSelected], color(Token::Text));
  surface(&st[(int)Style::CalmFill], Token::Calm, radius(Radius::Pill), false);
  surface(&st[(int)Style::PanelFocus], Token::Accent, radius(Radius::Card), false);
  lv_style_set_border_width(&st[(int)Style::PanelFocus], 0);
  surface(&st[(int)Style::PanelRest], Token::Calm, radius(Radius::Card), false);
  lv_style_set_border_width(&st[(int)Style::PanelRest], 0);
  surface(&st[(int)Style::PanelInk], Token::OnAccent, radius(Radius::Button), false);
  lv_style_set_border_width(&st[(int)Style::PanelInk], 0);
}

static void buildLauncher(lv_style_t* st) {
  lv_style_set_radius(&st[(int)Style::AppIcon], 18);
  lv_style_set_radius(&st[(int)Style::DockIcon], 14);
  lv_style_set_border_width(&st[(int)Style::AppIcon], 0);
  lv_style_set_border_width(&st[(int)Style::DockIcon], 0);
  // Fades the icon and its label together: opa reaches the children without
  // a layer.
  lv_style_set_opa(&st[(int)Style::AppIconPressed], LV_OPA_60);
  surface(&st[(int)Style::Glass], Token::Glass, radius(Radius::Card), false);
  lv_style_set_bg_opa(&st[(int)Style::Glass], GLASS_OPA[(int)s_scheme]);
  lv_style_set_border_width(&st[(int)Style::Glass], 0);
  surface(&st[(int)Style::GlassPressed], Token::Glass, -1, false);
  lv_style_set_bg_opa(&st[(int)Style::GlassPressed], GLASS_PRESSED_OPA[(int)s_scheme]);
  surface(&st[(int)Style::GlassLight], Token::GlassLight, radius(Radius::Card), false);
  lv_style_set_bg_opa(&st[(int)Style::GlassLight], GLASS_OPA[(int)s_scheme]);
  lv_style_set_border_width(&st[(int)Style::GlassLight], 0);
  surface(&st[(int)Style::GlassLightPressed], Token::GlassLight, -1, false);
  lv_style_set_bg_opa(&st[(int)Style::GlassLightPressed], GLASS_PRESSED_OPA[(int)s_scheme]);
  // None's thumbnail is the plain screen it stands for; a picture covers
  // the fill and the border.
  surface(&st[(int)Style::Thumb], Token::Bg, radius(Radius::Button), true);
  lv_style_t* thumbOn = &st[(int)Style::ThumbOn];
  lv_style_set_outline_width(thumbOn, 2);
  lv_style_set_outline_pad(thumbOn, 2);
  lv_style_set_outline_color(thumbOn, color(Token::Accent));
}

static void buildTiles() {
  for (int i = 0; i < TILE_STYLES; i++) {
    if (s_ready) lv_style_reset(&s_tile[i]);
    lv_style_init(&s_tile[i]);
    const uint32_t* c = i < 2 ? (s_scheme == Scheme::Dark ? TILE_DARK_LOW[i] : TILE_LIGHT_LOW[i]) : TILE_HIGH[i - 2];
    lv_style_set_bg_opa(&s_tile[i], LV_OPA_COVER);
    lv_style_set_bg_color(&s_tile[i], lv_color_hex(c[0]));
    lv_style_set_text_color(&s_tile[i], lv_color_hex(c[1]));
    lv_style_set_radius(&s_tile[i], radius(Radius::Button));
    lv_style_set_border_width(&s_tile[i], 0);
  }
}

static void build() {
  for (int i = 0; i < STYLE_COUNT; i++) {
    if (s_ready) lv_style_reset(&s_styles[i]);
    lv_style_init(&s_styles[i]);
  }
  for (int i = 0; i < TOKEN_COUNT; i++) {
    if (s_ready) lv_style_reset(&s_color[i]);
    lv_style_init(&s_color[i]);
    lv_style_set_text_color(&s_color[i], color((Token)i));
  }
  buildSurfaces(s_styles);
  buildInput(s_styles);
  buildBars(s_styles);
  buildGauges(s_styles);
  buildLauncher(s_styles);
  buildTiles();
  // The transition sits on both ends so the fade runs into and out of press.
  static const Style FADED[] = {Style::Card, Style::Button, Style::AccentButton, Style::ListRow,
                                Style::PressedOnBg, Style::PressedOnSurface, Style::Chip, Style::ChipOn,
                                Style::DangerButton};
  for (Style f : FADED) lv_style_set_transition(&s_styles[(int)f], &s_pressFade);
}

// What every new widget gets by type; components add the specifics.
static void applyTheme(lv_theme_t*, lv_obj_t* obj) {
  if (lv_obj_check_type(obj, &lv_label_class)) {
    lv_obj_add_style(obj, &s_text[(int)Type::Body], 0);
    lv_obj_add_style(obj, &s_color[(int)Token::Text], 0);
  } else if (lv_obj_check_type(obj, &lv_keyboard_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Keyboard], 0);
    lv_obj_add_style(obj, &s_text[(int)Type::Body], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Key], LV_PART_ITEMS);
    lv_obj_add_style(obj, &s_styles[(int)Style::KeyControl], LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_add_style(obj, &s_styles[(int)Style::PressedOnSurface], LV_PART_ITEMS | LV_STATE_PRESSED);
  } else if (lv_obj_check_type(obj, &lv_dropdownlist_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Card], 0);
    lv_obj_add_style(obj, &s_text[(int)Type::Body], 0);
    lv_obj_add_style(obj, &s_color[(int)Token::Text], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Scrollbar], LV_PART_SCROLLBAR);
    lv_obj_add_style(obj, &s_styles[(int)Style::ScrollbarScrolled], LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_obj_add_style(obj, &s_styles[(int)Style::ChipOn], LV_PART_SELECTED | LV_STATE_CHECKED);
    lv_obj_add_style(obj, &s_styles[(int)Style::PressedOnSurface], LV_PART_SELECTED | LV_STATE_PRESSED);
  } else if (lv_obj_check_type(obj, &lv_buttonmatrix_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], 0);
    lv_obj_add_style(obj, &s_text[(int)Type::Body], LV_PART_ITEMS);
    lv_obj_add_style(obj, &s_color[(int)Token::Text], LV_PART_ITEMS);
    lv_obj_add_style(obj, &s_styles[(int)Style::PressedOnSurface], LV_PART_ITEMS | LV_STATE_PRESSED);
  } else if (lv_obj_check_type(obj, &lv_textarea_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Field], 0);
    lv_obj_add_style(obj, &s_text[(int)Type::Body], 0);
    lv_obj_add_style(obj, &s_color[(int)Token::Text], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Scrollbar], LV_PART_SCROLLBAR);
    lv_obj_add_style(obj, &s_styles[(int)Style::ScrollbarScrolled], LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
    lv_obj_add_style(obj, &s_color[(int)Token::TextDim], LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_add_style(obj, &s_styles[(int)Style::Cursor], LV_PART_CURSOR);
  } else if (lv_obj_check_type(obj, &lv_slider_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchTrack], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchOn], LV_PART_INDICATOR);
    lv_obj_add_style(obj, &s_styles[(int)Style::SliderKnob], LV_PART_KNOB);
  } else if (lv_obj_check_type(obj, &lv_switch_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchTrack], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchOn], LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchKnob], LV_PART_KNOB);
    lv_obj_add_style(obj, &s_styles[(int)Style::SwitchKnobOn], LV_PART_KNOB | LV_STATE_CHECKED);
  } else if (lv_obj_check_type(obj, &lv_arc_class) || lv_obj_check_type(obj, &lv_spinner_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Ring], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::RingOn], LV_PART_INDICATOR);
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], LV_PART_KNOB);
  } else if (lv_obj_check_type(obj, &lv_roller_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Wheel], 0);
    lv_obj_add_style(obj, &s_text[(int)Type::Title], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::WheelSelected], LV_PART_SELECTED);
  } else if (lv_obj_check_type(obj, &lv_button_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Button], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::PressedOnSurface], LV_STATE_PRESSED);
  } else if (lv_obj_check_type(obj, &lv_obj_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Scrollbar], LV_PART_SCROLLBAR);
    lv_obj_add_style(obj, &s_styles[(int)Style::ScrollbarScrolled], LV_PART_SCROLLBAR | LV_STATE_SCROLLED);
  }
}

void begin(lv_display_t* disp) {
  lv_style_transition_dsc_init(&s_pressFade, PRESS_PROPS, lv_anim_path_ease_out, PRESS_FADE_MS, 0, nullptr);
  for (int i = 0; i < TYPE_COUNT; i++) {
    lv_style_init(&s_text[i]);
    lv_style_set_text_font(&s_text[i], font((Type)i));
  }
  static const int ICON_PX[] = {14, 16, 18, 24, 32};
  for (int i = 0; i < 5; i++) {
    lv_style_init(&s_icon[i]);
    lv_style_set_text_font(&s_icon[i], iconFont(ICON_PX[i]));
  }
  for (int i = 0; i < APP_COLORS; i++) {
    lv_style_init(&s_app[i]);
    lv_style_set_bg_opa(&s_app[i], LV_OPA_COVER);
    lv_style_set_bg_color(&s_app[i], lv_color_hex(APP_PALETTE[i][0]));
    lv_style_set_text_color(&s_app[i], lv_color_hex(APP_PALETTE[i][1]));
    lv_style_init(&s_appInk[i]);
    lv_style_set_text_color(&s_appInk[i], lv_color_hex(APP_PALETTE[i][1]));
  }
  build();
  s_ready = true;
  s_theme = lv_theme_create();
  lv_theme_set_apply_cb(s_theme, applyTheme);
  lv_display_set_theme(disp, s_theme);
}

void setScheme(Scheme s) {
  s_scheme = s;
  if (!s_ready) return;
  build();
  lv_obj_report_style_change(nullptr);
}

Scheme scheme() { return s_scheme; }

lv_style_t* style(Style s) { return &s_styles[(int)s]; }
lv_style_t* textStyle(Type t) { return &s_text[(int)t]; }
lv_style_t* colorStyle(Token t) { return &s_color[(int)t]; }
lv_style_t* iconStyle(int px) { return &s_icon[px == 14 ? 0 : px == 18 ? 2 : px == 24 ? 3 : px == 32 ? 4 : 1]; }

lv_style_t* appColorStyle(int app) {
  if (app < 0 || app >= APP_COLORS) app = 0;
  return &s_app[app];
}

lv_style_t* appInkStyle(int app) {
  if (app < 0 || app >= APP_COLORS) app = 0;
  return &s_appInk[app];
}

lv_style_t* tileStyle(int exp) {
  int i = exp - 1;
  if (i < 0) i = 0;
  if (i >= TILE_STYLES) i = TILE_STYLES - 1;
  return &s_tile[i];
}

lv_color_t color(Token t) {
  const uint32_t* pal = s_scheme == Scheme::Dark ? DARK : LIGHT;
  return lv_color_hex(pal[(int)t]);
}

lv_opa_t frostOpa() { return FROST_OPA[(int)s_scheme]; }

static const lv_font_t* baseFont(Type t) {
  switch (t) {
    case Type::Caption: return &inter_caption;
    case Type::Small: return &inter_small;
    case Type::Body: return &inter_body;
    case Type::BodyStrong: return &inter_body_strong;
    case Type::Title: return &inter_title;
    case Type::Display: return &inter_display;
    case Type::Badge: return &inter_badge;
    case Type::Numeral: return &inter_numeral;
  }
  return &inter_body;
}

// Text falls back to the emoji font for anything Inter lacks. The generated
// fonts are const, so the fallback goes on copies; the digit-only Display and
// Badge fonts never carry emoji.
const lv_font_t* font(Type t) {
  static lv_font_t text[TYPE_COUNT];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < TYPE_COUNT; i++) {
      text[i] = *baseFont((Type)i);
      if ((Type)i != Type::Display && (Type)i != Type::Badge && (Type)i != Type::Numeral) text[i].fallback = emojiFont();
    }
    ready = true;
  }
  return &text[(int)t];
}

const lv_font_t* iconFont(int px) {
  if (px == 14) return &lucide_14;
  if (px == 18) return &lucide_18;
  if (px == 24) return &lucide_24;
  if (px == 32) return &lucide_32;
  return &lucide_16;
}

// A fallback glyph is drawn on the primary font's baseline, and Lucide's em
// box sits on its own baseline (base_line 0) while Inter keeps a descender
// below it: an icon reached through Inter's fallback rides ~3 px above the
// letters. The copy lowers every glyph by user_data px, which centers the
// icon's em box on the text font's line.
static bool loweredGlyph(const lv_font_t* f, lv_font_glyph_dsc_t* g, uint32_t c, uint32_t next) {
  if (!lv_font_get_glyph_dsc_fmt_txt(f, g, c, next)) return false;
  g->ofs_y -= (int16_t)(intptr_t)f->user_data;
  return true;
}

const lv_font_t* textWithIcons(Type t, int px) {
  struct Chain {
    const lv_font_t* text;
    const lv_font_t* icons;
    lv_font_t textCopy, iconCopy;
  };
  static Chain chains[4];
  static int used = 0;
  const lv_font_t* tf = font(t);
  const lv_font_t* icf = iconFont(px);
  for (int i = 0; i < used; i++)
    if (chains[i].text == tf && chains[i].icons == icf) return &chains[i].textCopy;
  if (used == 4) return tf;
  Chain& c = chains[used++];
  c.text = tf;
  c.icons = icf;
  c.iconCopy = *icf;
  c.iconCopy.get_glyph_dsc = loweredGlyph;
  int32_t lower = (2 * tf->base_line - tf->line_height + icf->line_height + 1) / 2;
  c.iconCopy.user_data = (void*)(intptr_t)lower;
  c.iconCopy.fallback = tf->fallback;
  c.textCopy = *tf;
  c.textCopy.fallback = &c.iconCopy;
  return &c.textCopy;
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
