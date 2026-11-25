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

lv_obj_t* newScreen();
// A bare, non-scrolling container for layout.
lv_obj_t* box(lv_obj_t* parent);
lv_obj_t* label(lv_obj_t* parent, theme::Type type, theme::Token color, const char* text);
lv_obj_t* iconLabel(lv_obj_t* parent, theme::Icon icon, int px, theme::Token color);
// Setting a label relays out its parents even when the text is the same, so
// periodic refreshes only touch what changed.
void setText(lv_obj_t* l, const char* text);
// Swaps a label's text role (e.g. bold for unread) without restyling it when
// it already has that role.
void setType(lv_obj_t* l, theme::Type type);
// A label that stays on one line and ends in "..." when it does not fit.
void oneLine(lv_obj_t* l);

lv_obj_t* card(lv_obj_t* parent);
// lv_button based. A null onClick leaves the button disabled: shown, inert.
lv_obj_t* tappableCard(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx);
lv_obj_t* button(lv_obj_t* parent, lv_event_cb_t onClick, void* ctx);
lv_obj_t* accentButton(lv_obj_t* parent, const char* text, lv_event_cb_t onClick, void* ctx);
// A row of a list on the screen background: divider below, press highlight.
lv_obj_t* listRow(lv_obj_t* parent);
lv_obj_t* avatar(lv_obj_t* parent, int size);
// Count pill; its label is child 0.
lv_obj_t* badge(lv_obj_t* parent, int height);
// Back chevron (calls onBack) and a title; returns the header row.
lv_obj_t* header(lv_obj_t* scr, const char* title, lv_event_cb_t onBack, void* ctx);
// Full-screen dimmer on the top layer, swallowing touches behind it.
lv_obj_t* scrim();

}  // namespace touch
}  // namespace mishmesh

#endif
