#pragma once

#ifdef MISHMESH_TOUCH_UI

#include "Theme.h"
#include <lvgl.h>

namespace mishmesh {
namespace touch {

// The touch UI's components, on LVGL widgets. The theme (Theme.cpp) styles
// every widget by type; a component adds the styles of its role. Screens
// compose these and only set layout (size, flex, spacing from theme::space),
// never colors, fonts, borders or radii.

// Taller than wide, from the live display resolution (it changes on rotation).
bool portrait();
// In an LV_EVENT_SIZE_CHANGED handler: true when the object went between
// portrait and landscape shape. A screen gets this event from a rotation
// before its children are laid out again, so such a handler sets layout
// (flow, cells, sizes) and must not read laid-out sizes.
bool turned(lv_event_t* e);
// A press-locked object reports CLICKED wherever the finger lifts: a tap
// handler checks releasedOn(), and slidOff, on LV_EVENT_PRESSING, un-dims it
// once the finger leaves.
bool releasedOn(lv_event_t* e);
void slidOff(lv_event_t* e);

// Content starts under the shell's status bar, which floats over every screen.
lv_obj_t* newScreen();
// A bare container for layout: not scrollable, not clickable.
lv_obj_t* box(lv_obj_t* parent);
// Covers the whole glass, status bar and sheets too, while the loop blocks on
// work it cannot split (redrawing the wallpaper). Already rendered when this
// returns; delete it when the work is done.
lv_obj_t* busyCover(const char* text);
// The wallpaper as obj's background, pinned to frame (the glass, or a holder
// a screen carries) instead of to obj: a sheet is a window onto the blurred
// copy that lines up with the sharp one however far it is pulled, with no
// work per move. One opaque blit in place of obj's own fill and border, its
// corners cut to obj's radius. While the wallpaper is None obj keeps its own
// look.
void wallpaperBackdrop(lv_obj_t* obj, lv_obj_t* frame, bool blurred);
// Rows of the glass an opaque sheet hides right now, from an edge (y1 > y2:
// none). A screen's picture leaves them out: a drag frame would otherwise
// blit it in full under the sheet's own.
void wallpaperHidden(int32_t y1, int32_t y2);
// t over the wallpaper when one is shown (Text and TextDim become the
// on-image ink); anything else, or no wallpaper, t itself. A label or icon
// given on-image ink is marked for fitWallInk().
theme::Token wallInk(theme::Token t);
// The marked text under root takes light or dark ink from the picture under
// it, and glass (setGlass) the matching fill; text inside glass or a
// wallZone() follows that instead of measuring for itself. Lays root out
// first. Again after the picture or the layout changes.
void fitWallInk(lv_obj_t* root);
// One judgment for everything inside obj (a bar row), so its pieces never
// disagree.
void wallZone(lv_obj_t* obj);
lv_obj_t* label(lv_obj_t* parent, theme::Type type, theme::Token color, const char* text);
lv_obj_t* iconLabel(lv_obj_t* parent, theme::Icon icon, int px, theme::Token color);
// A square with one glyph centered in it (child 0); the caller adds the shape
// and fill. Not clickable: the caller makes it so.
lv_obj_t* iconTile(lv_obj_t* parent, int size, theme::Icon icon, int glyphPx);
// A launcher icon: iconTile in the app's own color and ink. shape is AppIcon
// or DockIcon. Overflow stays visible because the drawer hangs a badge over
// the icon's corner.
lv_obj_t* appTile(lv_obj_t* parent, int app, theme::Style shape, int size, int glyphPx);
// Setting a label relays out its parents even when the text is the same, so
// periodic refreshes only touch what changed.
void setText(lv_obj_t* l, const char* text);
// Swaps a label's text role (e.g. bold for unread) without restyling it when
// it already has that role.
void setType(lv_obj_t* l, theme::Type type);
// Swaps a label's color token.
void setColor(lv_obj_t* l, theme::Token color);
// A label that stays on one line and ends in "..." when it does not fit.
void oneLine(lv_obj_t* l);

lv_obj_t* card(lv_obj_t* parent);
// lv_button based. A null onClick leaves the button disabled: shown, inert.
lv_obj_t* tappableCard(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx);
lv_obj_t* button(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx);
// An enabled button whose events the caller wires (e.g. short and long press).
lv_obj_t* pressable(lv_obj_t* parent);
lv_obj_t* accentButton(lv_obj_t* parent, const char* text, lv_event_cb_t onClick, void* ctx);
// A row of a list on the screen background: divider below, press highlight.
lv_obj_t* listRow(lv_obj_t* parent);
lv_obj_t* avatar(lv_obj_t* parent, int size);
void setAvatarText(lv_obj_t* avatar, const char* text);
void setAvatarIcon(lv_obj_t* avatar, theme::Icon icon);
// Count pill; its label is child 0.
lv_obj_t* badge(lv_obj_t* parent, int height);
// Back chevron (calls onBack) and a title; returns the header row. It keeps
// a gap below itself, so content under it needs no top padding of its own.
lv_obj_t* header(lv_obj_t* scr, const char* title, lv_event_cb_t onBack, void* ctx);
// An icon button at the right end of a header (e.g. the settings gear).
lv_obj_t* headerAction(lv_obj_t* header, theme::Icon icon, lv_event_cb_t onClick, void* ctx);
// The screen's main action (done, send, save) in the accent color there.
lv_obj_t* headerButton(lv_obj_t* header, theme::Icon icon, lv_event_cb_t onClick, void* ctx);

// Settings screens: a scrolling column of rows under the header.
lv_obj_t* settingsList(lv_obj_t* scr);
// Space between groups of rows. Groups are not titled: the rows say what
// they are.
void groupGap(lv_obj_t* list);
// Label left, value (rowValue) right; drill shows a chevron. The value label
// is empty until set. lead (a theme::Icon, -1 for none) draws before the label
// and shifts the value to child 2, so rowValue() is for rows without one.
lv_obj_t* settingsRow(lv_obj_t* list, const char* text, lv_event_cb_t onClick, void* ctx, bool drill = false,
                      int lead = -1);
lv_obj_t* rowValue(lv_obj_t* row);
// A row ending in an lv_switch; onChange gets LV_EVENT_VALUE_CHANGED from the
// switch. Returns the switch.
lv_obj_t* switchRow(lv_obj_t* list, const char* text, bool on, lv_event_cb_t onChange, void* ctx);

// Label left, slider right. onChange gets LV_EVENT_VALUE_CHANGED while it is
// dragged (preview) and LV_EVENT_RELEASED at the end (commit); read the value
// from the returned slider. Returns the slider.
lv_obj_t* sliderRow(lv_obj_t* list, const char* text, int min, int max, int value, lv_event_cb_t onChange,
                    void* ctx);

// A dim label beside a value that wraps (a key, a location), not tappable.
// Returns the value label.
lv_obj_t* infoRow(lv_obj_t* list, const char* text, const char* value);

// A horizontally scrolling row of filter chips; one is checked at a time.
lv_obj_t* chipRow(lv_obj_t* parent);
lv_obj_t* chip(lv_obj_t* row, const char* text, lv_event_cb_t onClick, void* ctx);
void setChipChecked(lv_obj_t* chip, bool on);

// A favorite's star: filled yellow (the emoji) when on, an outline when off.
extern const char* const STAR_ON;
void setStar(lv_obj_t* label, bool on);

// Stands in for content still on its way.
lv_obj_t* spinner(lv_obj_t* parent);
// What a screen says when it has nothing to list, centered below its header.
// Hidden while the text is empty.
lv_obj_t* emptyState(lv_obj_t* scr, theme::Icon icon, const char* text);
void setEmptyText(lv_obj_t* empty, const char* text);

// Shows or hides with a short fade; hidden objects take no taps or space.
void fadeShow(lv_obj_t* obj, bool show);

// A segmented control's segment: icon only, or icon and text while checked.
lv_obj_t* tab(lv_obj_t* parent, theme::Icon icon, const char* text, lv_event_cb_t onClick, void* ctx);
void setTabChecked(lv_obj_t* tab, bool on);
// Icon only even while checked, the tabs sharing the row's width equally:
// five tabs in a portrait header.
// Takes effect on the label at the next setTabChecked().
void setTabCompact(lv_obj_t* tab, bool compact);

// Icon and text; accent marks the screen's main action. setAction swaps both
// (Start becomes Pause) without rebuilding the button.
lv_obj_t* actionButton(lv_obj_t* parent, theme::Icon icon, const char* text, bool accent,
                       lv_event_cb_t onClick, void* ctx);
void setAction(lv_obj_t* button, theme::Icon icon, const char* text);

// A tappable card in the screen color instead of the surface one (a city
// where it is night).
void setCardInset(lv_obj_t* card, bool on);
// A card or tile on the wallpaper: see-through glass instead of its surface,
// dark until fitWallInk() finds a bright picture under it. Its text takes
// wallInk().
void setGlass(lv_obj_t* obj);

// A picker's thumbnail above its name; tapping calls onClick. setThumbnail
// shows img at w x h (nullptr: a plain screen, for None) and can run again
// with the same buffer redrawn; setThumbChecked rings the current one.
lv_obj_t* thumbnail(lv_obj_t* parent, const char* name, lv_event_cb_t onClick, void* ctx);
void setThumbnail(lv_obj_t* thumb, const lv_image_dsc_t* img, int w, int h);
void setThumbChecked(lv_obj_t* thumb, bool on);

// Progress ring: an lv_arc that only shows, never takes a drag. Its value is
// in permille, filled clockwise from the top.
lv_obj_t* ring(lv_obj_t* parent, int size);
void setRing(lv_obj_t* ring, int permille, bool calm);

// Stacked bars filling a box's width, one per bucket, under a dashed line at
// limit. scale is the value at full height.
struct BarSeries {
  static const int MAX = 60;
  uint16_t lower[MAX], upper[MAX];
  int count;
  uint32_t scale;
  uint32_t limit;   // 0 for none
};
// data stays the caller's and must outlive the chart; lv_obj_invalidate()
// after changing it.
lv_obj_t* barChart(lv_obj_t* parent, const BarSeries* data);

// A spinning column of choices (lv_roller), options separated by '\n'.
lv_obj_t* wheel(lv_obj_t* parent, const char* options, int visibleRows);

// A short rounded bar or dot in the accent color, or the calm one.
lv_obj_t* fillPill(lv_obj_t* parent, bool calm);

// Full-screen dimmer on the top layer, swallowing touches behind it.
lv_obj_t* scrim();

}  // namespace touch
}  // namespace mishmesh

#endif
