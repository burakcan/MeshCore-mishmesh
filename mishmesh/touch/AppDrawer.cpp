#ifdef MISHMESH_TOUCH_UI

#include "AppDrawer.h"
#include "State.h"
#include "Theme.h"
#include "Ui.h"
#include <mishmesh/core/UiPrefs.h>
#include <stdint.h>
#include <stdio.h>

namespace mishmesh {
namespace touch {

using apps::App;
using theme::Style;
using theme::Token;
using theme::Type;

static const int ICON = 64;
static const int GLYPH = 32;
static const int BADGE_H = 16;
static const int HANDLE_W = 36;

static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
static const int32_t TALL_COLS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

void AppDrawer::begin(Host* host) {
  _host = host;
  lv_obj_t* top = lv_layer_top();

  _holder = box(top);
  lv_obj_add_flag(_holder, LV_OBJ_FLAG_FLOATING);
  lv_obj_set_size(_holder, LV_PCT(100), LV_PCT(100));

  // The sheet is a card with only its top corners round: the fill runs a
  // radius past the panel's bottom, off the glass, and the panel lets it.
  _panel = box(_holder);
  lv_obj_add_flag(_panel, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_set_size(_panel, LV_PCT(100), LV_PCT(100));
  lv_obj_set_flex_flow(_panel, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(_panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  _fill = box(_panel);
  lv_obj_add_flag(_fill, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_add_style(_fill, theme::style(Style::Card), 0);
  lv_obj_set_width(_fill, LV_PCT(100));
  // On the holder, which a launch carries along with Home's own picture.
  wallpaperBackdrop(_fill, _holder, true);

  lv_obj_t* handle = box(_panel);
  lv_obj_add_style(handle, theme::style(Style::SwitchTrack), 0);
  lv_obj_set_size(handle, HANDLE_W, 4);
  lv_obj_set_style_margin_top(handle, theme::space(2), 0);

  _grid = box(_panel);
  lv_obj_set_size(_grid, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_hor(_grid, theme::SIDE_PAD, 0);
  lv_obj_set_style_pad_top(_grid, theme::space(3), 0);
  lv_obj_set_style_pad_row(_grid, theme::space(3), 0);

  for (int i = 0; i < UiPrefs::TOUCH_APP_COUNT; i++) {
    App app = (App)i;
    if (!apps::available(app)) continue;
    // Press-locked like Home, so a drag that wanders off the icon stays one
    // pull of the sheet.
    lv_obj_t* cell = box(_grid);
    _sheet.pullFrom(cell);
    lv_obj_set_user_data(cell, (void*)(uintptr_t)app);
    lv_obj_add_event_cb(cell, iconClicked, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(cell, slidOff, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_style(cell, theme::style(Style::AppIconPressed), LV_STATE_PRESSED);
    lv_obj_set_size(cell, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    // Room for the badge, which hangs off the icon's corner.
    lv_obj_set_style_pad_all(cell, theme::space(1), 0);
    lv_obj_set_style_pad_row(cell, theme::space(1), 0);
    lv_obj_set_flex_flow(cell, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cell, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* icon = appTile(cell, i, Style::AppIcon, ICON, GLYPH);
    label(cell, Type::Caption, Token::Text, apps::label(app));

    if (app == App::Messages) {
      lv_obj_t* b = badge(icon, BADGE_H);
      lv_obj_add_flag(b, LV_OBJ_FLAG_IGNORE_LAYOUT);
      lv_obj_align(b, LV_ALIGN_TOP_RIGHT, theme::space(1), -theme::space(1));
      lv_subject_add_observer_obj(state::unreadCount(), unreadChanged, b, nullptr);
    }
  }
  arrange();

  _sheet.begin(pull::Edge::Bottom, _panel, theme::STATUS_BAR_H, this, moved, this);
  lv_obj_add_event_cb(top, layerResized, LV_EVENT_SIZE_CHANGED, this);
}

// Four across in landscape, three in portrait, in the catalog's order.
void AppDrawer::arrange() {
  static_assert(UiPrefs::TOUCH_APP_COUNT <= 3 * MAX_ROWS, "portrait's three columns run out of rows");
  bool tall = portrait();
  int cols = tall ? 3 : 4;
  int n = (int)lv_obj_get_child_count(_grid);
  int rows = (n + cols - 1) / cols;
  for (int r = 0; r < rows; r++) _rows[r] = LV_GRID_CONTENT;
  _rows[rows] = LV_GRID_TEMPLATE_LAST;
  lv_obj_set_grid_dsc_array(_grid, tall ? TALL_COLS : COLS, _rows);
  for (int i = 0; i < n; i++)
    lv_obj_set_grid_cell(lv_obj_get_child(_grid, i), LV_GRID_ALIGN_CENTER, i % cols, 1, LV_GRID_ALIGN_START,
                         i / cols, 1);
  int32_t h = lv_display_get_vertical_resolution(nullptr) - theme::STATUS_BAR_H;
  lv_obj_set_height(_fill, h + lv_obj_get_style_radius(_fill, LV_PART_MAIN));
}

// The sheet's own handler has capped the panel for the new height by now.
void AppDrawer::layerResized(lv_event_t* e) {
  AppDrawer* d = (AppDrawer*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) != lv_layer_top() || !turned(e)) return;
  d->arrange();
  d->_sheet.relayout();
}

void AppDrawer::unreadChanged(lv_observer_t* o, lv_subject_t* s) {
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

void AppDrawer::iconClicked(lv_event_t* e) {
  AppDrawer* d = (AppDrawer*)lv_event_get_user_data(e);
  if (d->dragged() || !releasedOn(e)) return;
  d->_host->launchApp((App)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e)));
}

void AppDrawer::moved(void* ctx, int32_t offset, int32_t height) {
  ((AppDrawer*)ctx)->_host->appDrawerMoved(offset, height);
}

void AppDrawer::openNow() {
  if (_sheet.openNow()) _host->appDrawerOpened(_sheet.scrim());
}

bool AppDrawer::lent() const { return lv_obj_get_parent(_holder) != lv_layer_top(); }

// A screen's children sit inside its padding; the holder still covers the
// glass. The handlers stay on scr: Home is deleted on leaving, and a later
// event finds the drawer already given back. Lent to scr already (a launch
// during the return slide), only shutAfter changes.
void AppDrawer::lendTo(lv_obj_t* scr, bool shutAfter) {
  _shutAfter = shutAfter;
  if (lv_obj_get_parent(_holder) == scr) return;
  lv_obj_set_parent(_holder, scr);
  lv_obj_set_pos(_holder, -lv_obj_get_style_space_left(scr, LV_PART_MAIN),
                 -lv_obj_get_style_space_top(scr, LV_PART_MAIN));
  lv_obj_set_size(_holder, lv_display_get_horizontal_resolution(nullptr),
                  lv_display_get_vertical_resolution(nullptr));
  lv_obj_add_event_cb(scr, transitionDone, LV_EVENT_SCREEN_LOADED, this);
  lv_obj_add_event_cb(scr, transitionDone, LV_EVENT_SCREEN_UNLOADED, this);
  lv_obj_add_event_cb(scr, transitionDone, LV_EVENT_DELETE, this);
}

// Under quick settings and the status bar again.
void AppDrawer::giveBack() {
  lv_obj_set_parent(_holder, lv_layer_top());
  lv_obj_move_to_index(_holder, 0);
  lv_obj_set_pos(_holder, 0, 0);
  lv_obj_set_size(_holder, LV_PCT(100), LV_PCT(100));
  if (_shutAfter) closeNow();
}

void AppDrawer::takeBack() {
  _shutAfter = false;
  giveBack();
  _host->appDrawerOpened(_sheet.scrim());
}

void AppDrawer::transitionDone(lv_event_t* e) {
  AppDrawer* d = (AppDrawer*)lv_event_get_user_data(e);
  if (lv_obj_get_parent(d->_holder) != lv_event_get_current_target(e)) return;
  // A launch from the return slide cuts that slide short, and Home reports
  // loaded then; the drawer has to stay under the app until Home goes.
  if (d->_shutAfter && lv_event_get_code(e) == LV_EVENT_SCREEN_LOADED) return;
  d->giveBack();
}

void AppDrawer::sheetOpened(PullSheet*, lv_obj_t* scrim) { _host->appDrawerOpened(scrim); }

void AppDrawer::sheetClosed(PullSheet*) { _host->appDrawerClosed(); }

}  // namespace touch
}  // namespace mishmesh

#endif
