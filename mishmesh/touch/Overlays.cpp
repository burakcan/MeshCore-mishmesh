#ifdef MISHMESH_TOUCH_UI

#include "Overlays.h"
#include "Ui.h"

namespace mishmesh {
namespace touch {

using theme::Token;
using theme::Type;

static const uint32_t BANNER_MS = 4000;
static const uint32_t SLIDE_MS = 180;
static const uint32_t DIALOG_FADE_MS = 120;
static const int DIALOG_BTN_H = 40;

static int32_t bannerWidth() { return lv_display_get_horizontal_resolution(nullptr) - 2 * theme::space(3); }

static int32_t dialogWidth() { return LV_PCT(portrait() ? 90 : 75); }

void Overlays::begin(lv_group_t* keys, Host* host) {
  _keys = keys;
  _host = host;
}

void Overlays::leaveScreen() {
  closeSheet();
  if (_confirming) closeDialog();
}

// What is up across a rotation keeps its margins.
void Overlays::resized() {
  if (_dialog != nullptr) lv_obj_set_width(lv_obj_get_child(_dialog, 0), dialogWidth());
  if (_banner != nullptr) lv_obj_set_width(_banner, bannerWidth());
}

void Overlays::takeKeys(lv_obj_t* obj) {
  lv_group_add_obj(_keys, obj);
  _host->overlaysChanged();
}

void Overlays::dropKeys(lv_obj_t* obj) {
  lv_group_remove_obj(obj);
  _host->overlaysChanged();
}

// With an action the dialog is a Cancel / action choice for confirm().
void Overlays::showDialog(const char* title, const char* body, const char* action) {
  closeDialog();
  _confirming = action != nullptr;
  _dialog = scrim();

  lv_obj_t* c = card(_dialog);
  lv_obj_set_size(c, dialogWidth(), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(c, theme::space(6), 0);
  lv_obj_set_style_pad_row(c, theme::space(3), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_center(c);
  lv_obj_set_width(label(c, Type::Title, Token::Text, title), LV_PCT(100));
  if (body[0] != '\0') {
    lv_obj_t* b = label(c, Type::Small, Token::TextDim, body);
    lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(b, LV_PCT(100));
  }
  if (action == nullptr) {
    lv_obj_set_size(accentButton(c, "Dismiss", dialogDismiss, this), LV_PCT(100), DIALOG_BTN_H);
  } else {
    lv_obj_t* row = box(c);
    lv_obj_set_size(row, LV_PCT(100), DIALOG_BTN_H);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, theme::space(3), 0);
    lv_obj_t* cancel = button(row, dialogDismiss, this);
    lv_obj_set_height(cancel, LV_PCT(100));
    lv_obj_set_flex_grow(cancel, 1);
    lv_obj_center(label(cancel, Type::BodyStrong, Token::Text, "Cancel"));
    // Every confirm guards something that cannot be undone.
    lv_obj_t* ok = button(row, confirmClicked, this);
    lv_obj_add_style(ok, theme::style(theme::Style::DangerButton), 0);
    lv_obj_center(label(ok, Type::BodyStrong, Token::OnDanger, action));
    lv_obj_set_height(ok, LV_PCT(100));
    lv_obj_set_flex_grow(ok, 1);
  }
  lv_obj_add_event_cb(_dialog, dialogDismiss, LV_EVENT_CANCEL, this);
  takeKeys(_dialog);
  lv_obj_fade_in(_dialog, DIALOG_FADE_MS, 0);
}

// The dialog stops being the dialog at once and fades out on its own. Its scrim
// keeps swallowing touches until it is gone.
void Overlays::closeDialog() {
  if (_dialog == nullptr) return;
  _host->dialogClosed();
  _confirming = false;
  _confirmFn = nullptr;
  lv_obj_t* d = _dialog;
  _dialog = nullptr;
  lv_obj_fade_out(d, DIALOG_FADE_MS, 0);
  lv_obj_delete_delayed(d, DIALOG_FADE_MS);
  dropKeys(d);
}

void Overlays::dialogDismiss(lv_event_t* e) {
  ((Overlays*)lv_event_get_user_data(e))->closeDialog();
}

void Overlays::confirm(const char* title, const char* body, const char* action, Nav::ConfirmFn fn,
                       void* ctx) {
  showDialog(title, body, action);
  _confirmFn = fn;
  _confirmCtx = ctx;
}

void Overlays::confirmClicked(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  Nav::ConfirmFn fn = self->_confirmFn;
  void* ctx = self->_confirmCtx;
  self->closeDialog();
  if (fn != nullptr) fn(ctx);
}

void Overlays::openSheet(const char* const* rows, int n, Nav::PickFn pick, void* ctx, int checked) {
  closeSheet();
  _pick = pick;
  _pickCtx = ctx;
  _sheet = scrim();
  lv_obj_add_event_cb(_sheet, sheetDismiss, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_sheet, sheetDismiss, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_sheet, sheetDeleted, LV_EVENT_DELETE, this);

  lv_obj_t* c = card(_sheet);
  lv_obj_set_size(c, LV_PCT(100), LV_SIZE_CONTENT);
  lv_obj_set_style_max_height(c, LV_PCT(85), 0);
  lv_obj_set_style_pad_all(c, theme::space(2), 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  // Long lists (ten quick replies) scroll inside the sheet.
  lv_obj_add_flag(c, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
  lv_obj_set_scroll_dir(c, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_t* current = nullptr;
  for (int i = 0; i < n; i++) {
    lv_obj_t* r = listRow(c);
    lv_obj_set_size(r, LV_PCT(100), theme::ROW_H);
    lv_obj_set_style_pad_hor(r, theme::space(4), 0);
    if (i == n - 1) lv_obj_set_style_border_width(r, 0, 0);
    lv_obj_set_user_data(r, (void*)(intptr_t)i);
    lv_obj_add_event_cb(r, sheetRowClicked, LV_EVENT_CLICKED, this);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* l = label(r, Type::Body, Token::Text, rows[i]);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    if (i == checked) {
      iconLabel(r, theme::Icon::Check, 18, Token::Accent);
      current = r;
    }
  }
  takeKeys(_sheet);

  lv_obj_update_layout(c);
  // A long list (eighteen keyboard languages) opens on the current choice.
  if (current != nullptr) lv_obj_scroll_to_view(current, LV_ANIM_OFF);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, c);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_values(&a, lv_obj_get_height(c), 0);
  lv_anim_set_duration(&a, SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

static void sheetSlide(void* scrim, int32_t y) { lv_obj_set_y(lv_obj_get_child((lv_obj_t*)scrim, 0), y); }

// The sheet is gone at once for Back and focus, and slides away on its own.
void Overlays::closeSheet() {
  if (_sheet == nullptr) return;
  lv_obj_t* s = _sheet;
  _sheet = nullptr;
  lv_obj_t* card = lv_obj_get_child(s, 0);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, s);
  lv_anim_set_exec_cb(&a, sheetSlide);
  lv_anim_set_values(&a, lv_obj_get_y(card), lv_obj_get_height(card));
  lv_anim_set_duration(&a, SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
  lv_obj_fade_out(s, SLIDE_MS, 0);
  dropKeys(s);
}

void Overlays::sheetRowClicked(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  int row = (int)(intptr_t)lv_obj_get_user_data((lv_obj_t*)lv_event_get_current_target(e));
  Nav::PickFn pick = self->_pick;
  void* ctx = self->_pickCtx;
  self->closeSheet();
  if (pick != nullptr) pick(ctx, row);
}

// Taps on the card or its rows land on them, so a click on the scrim itself
// is a tap outside the sheet.
void Overlays::sheetDismiss(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_CANCEL || lv_event_get_target(e) == self->_sheet) self->closeSheet();
}

void Overlays::sheetDeleted(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  if (self->_sheet != lv_event_get_target(e)) return;
  self->_sheet = nullptr;
  self->_host->overlaysChanged();
}

void Overlays::showBanner(const ConvoKey& k, const char* name, const char* preview) {
  closeBanner();
  _bannerKey = k;
  _banner = card(lv_layer_top());
  lv_obj_set_size(_banner, bannerWidth(), LV_SIZE_CONTENT);
  lv_obj_set_style_pad_all(_banner, theme::space(4), 0);
  lv_obj_set_flex_flow(_banner, LV_FLEX_FLOW_COLUMN);
  lv_obj_add_flag(_banner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(_banner, bannerClicked, LV_EVENT_CLICKED, this);
  lv_obj_add_event_cb(_banner, bannerBack, LV_EVENT_CANCEL, this);
  lv_obj_add_event_cb(_banner, bannerDeleted, LV_EVENT_DELETE, this);
  label(_banner, Type::BodyStrong, Token::Text, name);
  oneLine(label(_banner, Type::Small, Token::TextDim, preview));
  lv_obj_align(_banner, LV_ALIGN_TOP_MID, 0, theme::space(3));
  lv_obj_remove_flag(_banner, LV_OBJ_FLAG_CLICK_FOCUSABLE);
  if (_dialog != nullptr) lv_obj_move_foreground(_dialog);
  takeKeys(_banner);

  // Slides in, waits, slides back out and deletes itself. Deleting the
  // banner early (tap, Back, a newer banner) cancels both.
  int32_t hidden = -theme::HEADER_H * 2;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _banner);
  lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_y);
  lv_anim_set_values(&a, hidden, theme::space(3));
  lv_anim_set_duration(&a, SLIDE_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
  // Without this the slide-out replaces the slide-in the moment it is
  // started: same object, same setter.
  lv_anim_set_early_apply(&a, false);
  lv_anim_set_values(&a, theme::space(3), hidden);
  lv_anim_set_delay(&a, SLIDE_MS + BANNER_MS);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
}

void Overlays::closeBanner() {
  if (_banner != nullptr) lv_obj_delete(_banner);
}

void Overlays::bannerClicked(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  self->closeBanner();
  self->_host->bannerTapped(self->_bannerKey);
}

void Overlays::bannerBack(lv_event_t* e) { ((Overlays*)lv_event_get_user_data(e))->closeBanner(); }

void Overlays::bannerDeleted(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  if (self->_banner != lv_event_get_target(e)) return;
  self->_banner = nullptr;
  self->_host->overlaysChanged();
}

static int32_t toastTop() { return lv_display_get_vertical_resolution(nullptr) - theme::ROW_H - theme::space(5); }

static void setOpacity(void* obj, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)obj, (lv_opa_t)v, 0); }

void Overlays::toast(const char* text) {
  static const uint32_t SHOWN_MS = 2200, FADE_MS = 160;
  if (_toast != nullptr) lv_obj_delete(_toast);
  _toast = card(lv_layer_top());
  lv_obj_set_size(_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_style_max_width(_toast, bannerWidth(), 0);
  lv_obj_set_style_pad_hor(_toast, theme::space(5), 0);
  lv_obj_set_style_pad_ver(_toast, theme::space(3), 0);
  // It answers a tap; it never takes one.
  lv_obj_remove_flag(_toast, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t* l = label(_toast, Type::Small, Token::Text, text);
  lv_obj_set_style_max_width(l, bannerWidth() - 2 * theme::space(5), 0);
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_align(_toast, LV_ALIGN_TOP_MID, 0, toastTop());
  lv_obj_add_event_cb(_toast, toastDeleted, LV_EVENT_DELETE, this);
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, _toast);
  lv_anim_set_exec_cb(&a, setOpacity);
  lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_duration(&a, FADE_MS);
  lv_anim_start(&a);
  // As with the banner: applied early, this one would replace the fade-in.
  lv_anim_set_early_apply(&a, false);
  lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
  lv_anim_set_delay(&a, SHOWN_MS);
  lv_anim_set_completed_cb(&a, lv_obj_delete_anim_completed_cb);
  lv_anim_start(&a);
}

void Overlays::toastDeleted(lv_event_t* e) {
  Overlays* self = (Overlays*)lv_event_get_user_data(e);
  if (self->_toast == lv_event_get_target(e)) self->_toast = nullptr;
}

}  // namespace touch
}  // namespace mishmesh

#endif
