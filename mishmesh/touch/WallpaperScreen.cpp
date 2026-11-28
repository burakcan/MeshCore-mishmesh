#ifdef MISHMESH_TOUCH_UI

#include "WallpaperScreen.h"
#include "Ui.h"
#include "Wallpaper.h"
#include <stdint.h>
#include <mishmesh/core/SdCard.h>

namespace mishmesh {
namespace touch {

using theme::Token;

// The panel's shape, small: three across either way round.
static const int THUMB_LONG = 88;
static const int THUMB_SHORT = 66;
static_assert(THUMB_LONG * THUMB_SHORT <= Wallpaper::THUMB_PIXELS, "a thumbnail outgrows its slot");
static_assert(THUMB_LONG <= WALLPAPER_THUMB_MAX_SIDE, "a thumbnail outgrows its slot");

static const int32_t COLS[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};

lv_obj_t* WallpaperScreen::build(Nav* nav) {
  _nav = nav;
  lv_obj_t* scr = newScreen();
  lv_obj_set_flex_flow(scr, LV_FLEX_FLOW_COLUMN);
  header(scr, "Wallpaper", backClicked, this);
  lv_obj_t* list = settingsList(scr);
  lv_obj_t* grid = box(list);
  lv_obj_set_size(grid, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_row(grid, theme::space(2), 0);
  for (int i = 0; i < WALLPAPER_CHOICES; i++) {
    _thumbs[i] = thumbnail(grid, wallpaperName((WallpaperChoice)i), thumbClicked, this);
    lv_obj_set_user_data(_thumbs[i], (void*)(uintptr_t)i);
  }
  arrange(grid);
  groupGap(list);
  _upload = settingsRow(list, "Upload from browser", uploadClicked, this, true);
  _screen = scr;
  refresh();
  lv_obj_add_event_cb(scr, resized, LV_EVENT_SIZE_CHANGED, this);
  lv_obj_add_event_cb(scr, deleted, LV_EVENT_DELETE, this);
  // A screen still sliding out shares this instance; its timer goes first.
  if (_tick != nullptr) lv_timer_delete(_tick);
  _tick = lv_timer_create(tick, 500, this);
  return scr;
}

// Custom drops out where this orientation has no picture, and the rest close
// up behind it.
void WallpaperScreen::arrange(lv_obj_t* grid) {
  int n = 0;
  for (int i = 0; i < WALLPAPER_CHOICES; i++)
    if (!lv_obj_has_flag(_thumbs[i], LV_OBJ_FLAG_HIDDEN)) n++;
  int rows = (n + 2) / 3;
  for (int r = 0; r < rows; r++) _rows[r] = LV_GRID_CONTENT;
  _rows[rows] = LV_GRID_TEMPLATE_LAST;
  lv_obj_set_grid_dsc_array(grid, COLS, _rows);
  for (int i = 0, k = 0; i < WALLPAPER_CHOICES; i++) {
    if (lv_obj_has_flag(_thumbs[i], LV_OBJ_FLAG_HIDDEN)) continue;
    lv_obj_set_grid_cell(_thumbs[i], LV_GRID_ALIGN_CENTER, k % 3, 1, LV_GRID_ALIGN_START, k / 3, 1);
    k++;
  }
}

// Thumbnails are drawn at the shape the glass has now. Mounting the card or
// reading Custom's file stalls the loop for up to a few hundred ms, so that
// happens under a cover.
void WallpaperScreen::refresh() {
  bool tall = portrait();
  int w = tall ? THUMB_SHORT : THUMB_LONG, h = tall ? THUMB_LONG : THUMB_SHORT;
  SdCard* sd = wallpaper().card();
  lv_obj_t* cover = nullptr;
  if (wallpaper().thumbnailSlow(WallpaperChoice::Custom, w, h)) cover = busyCover("Reading card...");
  if (sd != nullptr) sd->mount();
  for (int i = 0; i < WALLPAPER_CHOICES; i++) {
    WallpaperChoice c = (WallpaperChoice)i;
    const lv_image_dsc_t* img = c == WallpaperChoice::None ? nullptr : wallpaper().thumbnail(c, w, h);
    if (c == WallpaperChoice::Custom && img == nullptr) {
      lv_obj_add_flag(_thumbs[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(_thumbs[i], LV_OBJ_FLAG_HIDDEN);
    setThumbnail(_thumbs[i], img, w, h);
  }
  if (cover != nullptr) lv_obj_delete(cover);
  arrange(lv_obj_get_parent(_thumbs[0]));
  mark();
  showCard();
}

void WallpaperScreen::showCard() {
  SdCard* sd = wallpaper().card();
  SdState s = sd != nullptr ? sd->state() : SdState::NoCard;
  _card = (uint8_t)s;
  bool ok = s == SdState::Ready;
  setText(rowValue(_upload), ok ? "" : s == SdState::Unreadable ? "Can't read SD card" : "Insert SD card");
  setColor(lv_obj_get_child(_upload, 0), ok ? Token::Text : Token::TextDim);
  if (ok) lv_obj_remove_state(_upload, LV_STATE_DISABLED);
  else lv_obj_add_state(_upload, LV_STATE_DISABLED);
  lv_obj_t* chevron = lv_obj_get_child(_upload, 2);
  if (ok) lv_obj_remove_flag(chevron, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(chevron, LV_OBJ_FLAG_HIDDEN);
}

void WallpaperScreen::mark() {
  for (int i = 0; i < WALLPAPER_CHOICES; i++) setThumbChecked(_thumbs[i], (WallpaperChoice)i == wallpaper().choice());
}

void WallpaperScreen::thumbClicked(lv_event_t* e) {
  WallpaperScreen* self = (WallpaperScreen*)lv_event_get_user_data(e);
  WallpaperChoice c = (WallpaperChoice)(uintptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  if (c == wallpaper().choice()) return;
  self->_nav->setWallpaper(c);
  self->mark();
}

void WallpaperScreen::uploadClicked(lv_event_t* e) {
  ((WallpaperScreen*)lv_event_get_user_data(e))->_nav->openWallpaperUpload();
}

// A turn arrives inside LVGL's layout pass, where the cover cannot render.
void WallpaperScreen::resized(lv_event_t* e) {
  WallpaperScreen* self = (WallpaperScreen*)lv_event_get_user_data(e);
  if (lv_event_get_target(e) == lv_event_get_current_target(e) && turned(e)) lv_async_call(refreshLater, self);
}

void WallpaperScreen::refreshLater(void* self) {
  WallpaperScreen* s = (WallpaperScreen*)self;
  if (s->_screen != nullptr) s->refresh();
}

// A card going in or out changes the upload row and whether Custom shows.
void WallpaperScreen::tick(lv_timer_t* t) {
  WallpaperScreen* self = (WallpaperScreen*)lv_timer_get_user_data(t);
  SdCard* sd = wallpaper().card();
  if (sd != nullptr && (uint8_t)sd->state() != self->_card) self->refresh();
}

void WallpaperScreen::deleted(lv_event_t* e) {
  WallpaperScreen* self = (WallpaperScreen*)lv_event_get_user_data(e);
  if (self->_screen != lv_event_get_target(e)) return;
  lv_timer_delete(self->_tick);
  self->_tick = nullptr;
  self->_screen = nullptr;
}

void WallpaperScreen::backClicked(lv_event_t* e) { ((WallpaperScreen*)lv_event_get_user_data(e))->_nav->back(); }

}  // namespace touch
}  // namespace mishmesh

#endif
