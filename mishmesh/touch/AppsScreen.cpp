#ifdef MISHMESH_TOUCH_UI

#include "AppsScreen.h"
#include "State.h"
#include "Ui.h"
#include <mishmesh/core/UiPrefs.h>
#include <stdint.h>
#include <stdio.h>

namespace mishmesh {
namespace touch {

using theme::Icon;
using theme::Token;
using theme::Type;

static const int BADGE_H = 16;

struct Tile {
  AppsScreen::App app;
  const char* label;
  Icon icon;
};

static const Tile TILES[] = {
  {AppsScreen::App::Messages, "Messages", Icon::Chat},
  {AppsScreen::App::Contacts, "Contacts", Icon::Users},
  {AppsScreen::App::Advert, "Advert", Icon::Radio},
  {AppsScreen::App::Clock, "Clock", Icon::Clock},
  {AppsScreen::App::Airtime, "Airtime", Icon::Activity},
  {AppsScreen::App::Game2048, "2048", Icon::Gamepad},
  {AppsScreen::App::Settings, "Settings", Icon::Settings},
  {AppsScreen::App::About, "About", Icon::Info},
};
static const int TILE_COUNT = sizeof(TILES) / sizeof(TILES[0]);
static_assert(UiPrefs::TOUCH_APP_COUNT == (int)AppsScreen::App::About + 1,
              "UiPrefs::TOUCH_APP_COUNT must track AppsScreen::App");

const char* AppsScreen::appLabel(App a) {
  for (int i = 0; i < TILE_COUNT; i++)
    if (TILES[i].app == a) return TILES[i].label;
  return "";
}

Icon AppsScreen::appIcon(App a) {
  for (int i = 0; i < TILE_COUNT; i++)
    if (TILES[i].app == a) return TILES[i].icon;
  return Icon::Grid;
}

static const int32_t COL_DSC[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
static const int32_t ROW_DSC[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
static const int32_t TALL_COL_DSC[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
static const int32_t TALL_ROW_DSC[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
static_assert(TILE_COUNT <= 8, "the landscape grid holds 4x2 tiles");

// Four columns in landscape, three in portrait.
static void layTiles(lv_obj_t* grid) {
  bool tall = portrait();
  int cols = tall ? 3 : 4;
  lv_obj_set_grid_dsc_array(grid, tall ? TALL_COL_DSC : COL_DSC, tall ? TALL_ROW_DSC : ROW_DSC);
  for (int i = 0; i < (int)lv_obj_get_child_count(grid); i++)
    lv_obj_set_grid_cell(lv_obj_get_child(grid, i), LV_GRID_ALIGN_STRETCH, i % cols, 1, LV_GRID_ALIGN_STRETCH,
                         i / cols, 1);
}

static void screenTurned(lv_event_t* e) {
  if (turned(e)) layTiles((lv_obj_t*)lv_event_get_user_data(e));
}

lv_obj_t* AppsScreen::build(AvailableFn available, OpenFn onOpen, BackFn onBack, void* ctx) {
  _onOpen = onOpen;
  _onBack = onBack;
  _ctx = ctx;

  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Apps", backClicked, this);

  lv_obj_t* grid = box(scr);
  lv_obj_set_width(grid, LV_PCT(100));
  lv_obj_set_flex_grow(grid, 1);
  lv_obj_set_style_pad_hor(grid, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_bottom(grid, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_row(grid, theme::space(3), 0);
  lv_obj_set_style_pad_column(grid, theme::space(3), 0);

  for (int i = 0; i < TILE_COUNT; i++) {
    const Tile& t = TILES[i];
    bool live = available(t.app);
    lv_obj_t* tile = button(grid, live ? tileClicked : nullptr, this);
    lv_obj_set_user_data(tile, (void*)(uintptr_t)t.app);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(tile, theme::space(2), 0);
    Token color = live ? Token::Text : Token::TextDim;
    iconLabel(tile, t.icon, 24, color);
    label(tile, Type::Caption, color, t.label);

    if (t.app == App::Messages) {
      lv_obj_t* b = badge(tile, BADGE_H);
      lv_obj_add_flag(b, LV_OBJ_FLAG_IGNORE_LAYOUT);
      lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -theme::space(1), theme::space(1));
      lv_subject_add_observer_obj(state::unreadCount(), unreadChanged, b, nullptr);
    }
  }
  layTiles(grid);
  lv_obj_add_event_cb(scr, screenTurned, LV_EVENT_SIZE_CHANGED, grid);
  return scr;
}

void AppsScreen::unreadChanged(lv_observer_t* o, lv_subject_t* s) {
  lv_obj_t* b = lv_observer_get_target_obj(o);
  int n = lv_subject_get_int(s);
  if (n == 0) {
    lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  char buf[8];
  if (n > 99) snprintf(buf, sizeof(buf), "99+");
  else snprintf(buf, sizeof(buf), "%d", n);
  setText(lv_obj_get_child(b, 0), buf);
  lv_obj_remove_flag(b, LV_OBJ_FLAG_HIDDEN);
}

void AppsScreen::tileClicked(lv_event_t* e) {
  AppsScreen* self = (AppsScreen*)lv_event_get_user_data(e);
  App app = (App)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (self->_onOpen) self->_onOpen(self->_ctx, app);
}

void AppsScreen::backClicked(lv_event_t* e) {
  AppsScreen* self = (AppsScreen*)lv_event_get_user_data(e);
  if (self->_onBack) self->_onBack(self->_ctx);
}

}  // namespace touch
}  // namespace mishmesh

#endif
