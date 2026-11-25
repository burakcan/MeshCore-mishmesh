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
  "\xEE\x90\x89",   // Repeater (radio-tower)
  "\xEE\x8A\x96",   // Timer (hourglass)
  "\xEE\x87\xA0",   // Pomodoro (timer)
  "\xEE\x86\xAD",   // Stopwatch (watch)
  "\xEE\x86\xAC",   // VolumeOff (volume-x)
};

static const uint8_t SPACE[] = {2, 4, 6, 8, 10, 12, 16};

static const int STYLE_COUNT = (int)Style::Scrim + 1;
static const int TYPE_COUNT = (int)Type::Badge + 1;
static const int TOKEN_COUNT = (int)Token::OnAccent + 1;
static lv_style_t s_styles[STYLE_COUNT];
static lv_style_t s_text[TYPE_COUNT];
static lv_style_t s_color[TOKEN_COUNT];
static lv_style_t s_icon[3];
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
  lv_style_t* st = s_styles;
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
  surface(&st[(int)Style::Scrollbar], Token::TextDim, radius(Radius::Pill), false);
  lv_style_set_width(&st[(int)Style::Scrollbar], 3);
  surface(&st[(int)Style::Scrim], Token::Bg, -1, false);
  lv_style_set_bg_opa(&st[(int)Style::Scrim], LV_OPA_60);
  // The transition sits on both ends so the fade runs into and out of press.
  static const Style FADED[] = {Style::Card, Style::Button, Style::AccentButton, Style::ListRow,
                                Style::PressedOnBg, Style::PressedOnSurface};
  for (Style f : FADED) lv_style_set_transition(&st[(int)f], &s_pressFade);
}

// What every new widget gets by type; components add the specifics.
static void applyTheme(lv_theme_t*, lv_obj_t* obj) {
  if (lv_obj_check_type(obj, &lv_label_class)) {
    lv_obj_add_style(obj, &s_text[(int)Type::Body], 0);
    lv_obj_add_style(obj, &s_color[(int)Token::Text], 0);
  } else if (lv_obj_check_type(obj, &lv_button_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Button], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::PressedOnSurface], LV_STATE_PRESSED);
  } else if (lv_obj_check_type(obj, &lv_obj_class)) {
    lv_obj_add_style(obj, &s_styles[(int)Style::Plain], 0);
    lv_obj_add_style(obj, &s_styles[(int)Style::Scrollbar], LV_PART_SCROLLBAR);
  }
}

void begin(lv_display_t* disp) {
  lv_style_transition_dsc_init(&s_pressFade, PRESS_PROPS, lv_anim_path_ease_out, PRESS_FADE_MS, 0, nullptr);
  for (int i = 0; i < TYPE_COUNT; i++) {
    lv_style_init(&s_text[i]);
    lv_style_set_text_font(&s_text[i], font((Type)i));
  }
  static const int ICON_PX[] = {14, 16, 18};
  for (int i = 0; i < 3; i++) {
    lv_style_init(&s_icon[i]);
    lv_style_set_text_font(&s_icon[i], iconFont(ICON_PX[i]));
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
lv_style_t* iconStyle(int px) { return &s_icon[px == 14 ? 0 : px == 18 ? 2 : 1]; }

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
