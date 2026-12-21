#ifndef THEME_H
#define THEME_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

// The handful of colours the whole UI is built from. Two presets (dark and
// light) live in theme.c; everything on screen pulls from the active one.
typedef struct {
	lv_color_t screen_bg;	   // page background
	lv_color_t surface;		   // list rows, cards
	lv_color_t surface_pressed; // the same, while a finger is on it
	lv_color_t panel;		   // status bar and the player's control block
	lv_color_t cover_bg;	   // behind the artwork, when a track has none
	lv_color_t text_primary;
	lv_color_t text_secondary;
	lv_color_t accent;		   // the colour used for active things
	lv_color_t on_accent;	   // text and glyphs drawn on an accent fill
	lv_color_t elevated;	   // sheets and chips raised above a card
	lv_color_t divider;		   // hairlines between rows
	lv_color_t quiet;		   // captions, hints, disabled glyphs
	bool dark;
} theme_palette_t;

// Design tokens shared by every page (Sonix R1 design reference v1.0). The
// canvas is 480 x 800; everything is laid out on an 8 px rhythm.
#define UI_MARGIN 24
#define UI_UNIT 8
#define UI_TRANSPORT_TARGET 96 // previous / next hit region
#define UI_PLAY_TARGET 104	   // play / pause hit region
#define UI_BUTTON_H 60		   // primary action buttons
#define UI_ROW_H 76			   // two-line list rows
#define UI_NAV_H 68			   // bottom navigation bar
#define UI_MINI_H 68		   // mini-player above it
#define UI_RADIUS 20		   // cards and tiles
#define UI_RADIUS_SMALL 14	   // rows, chips
#define UI_MS_PRESS 80
#define UI_MS_SHEET 160
#define UI_MS_ROUTE 180

// Shared styles. Widgets add these instead of setting colours themselves,
// which is what makes switching themes a one-liner: update the style, LVGL
// repaints everything using it.
extern lv_style_t theme_style_screen;
extern lv_style_t theme_style_panel;
extern lv_style_t theme_style_card;
extern lv_style_t theme_style_card_pressed;
extern lv_style_t theme_style_text;
extern lv_style_t theme_style_text_dim;
extern lv_style_t theme_style_icon;
extern lv_style_t theme_style_switch;
extern lv_style_t theme_style_switch_checked; // image_recolor for monochrome icons

// A plain accent-coloured fill. Anything that has to follow the accent colour
// without the page repainting it adds this instead of setting the colour by
// hand: the sliders' filled part, the pill buttons. A hand-set colour is a
// snapshot -- it keeps whichever accent was live when the page was built, and
// does not follow a later change.
extern lv_style_t theme_style_accent_bg;

// Text drawn on top of theme_style_accent_bg: dark ink on the lime accent,
// white on the olive one. Pair the two instead of hard-coding white.
extern lv_style_t theme_style_on_accent;

// Text and monochrome icons drawn in the accent colour itself, on the page --
// a caption, a group's glyph. A style, so it follows a palette change the way
// a colour copied out of theme() at build time cannot.
extern lv_style_t theme_style_accent_ink;

// Raised surfaces -- sheets, chips, the mini-player -- and hairlines.
extern lv_style_t theme_style_elevated;
extern lv_style_t theme_style_divider;
extern lv_style_t theme_style_text_quiet;

// The unfilled part of a slider's track: the secondary text colour at low
// opacity, which reads as a quiet groove on both palettes.
extern lv_style_t theme_style_slider_track;

// Anything that can't be expressed as a style -- an icon recoloured at runtime,
// the blurred artwork behind the controls -- registers a callback here and gets
// called after every switch.
typedef void (*theme_refresh_cb_t)(void);
void theme_register_refresh(theme_refresh_cb_t cb);

// The ring that tells a slider's knob from what is behind it. In the dark
// theme a hairline of black is plenty; in the light one the cards are nearly
// white too, so a white knob needs a real grey outline not to vanish into
// them. Call it when the slider is built and from the page's theme-refresh
// callback -- the colour depends on the theme in force.
void theme_apply_slider_knob(lv_obj_t *slider);

// Builds the shared styles. Call once, before any screen is created.
void theme_init(void);

// Call with the page about to be put on screen. A theme, accent or tint change
// walks only the page the user is looking at; this is what walks a page that
// was hidden when the palette moved, and does nothing when it was not.
void theme_notify_screen_shown(lv_obj_t *screen);

const theme_palette_t *theme(void);
bool theme_is_dark(void);

// Switches between the two presets and repaints the UI.
void theme_toggle(void);

// The accent colour, chosen from a fixed set of presets (Appearance > Accent
// colour): 0 Sonix (default: lime on dark, olive on light), 1 orange,
// 2 yellow, 3 green, 4 purple, 5 pink.
// Applies to both dark and light palettes, persists in the config.
#define THEME_ACCENT_COUNT 6
lv_color_t theme_accent_preset(int index);
int theme_get_accent(void);
void theme_set_accent(int index);

// Picks a specific theme rather than flipping; no-op when already active.
void theme_set_dark(bool dark);

// The dynamic tint (Appearance > Dynamic tint): the neutral colours --
// backgrounds, cards, the status bar -- borrow the accent's hue, the way
// Material You colours a system from one seed. Each colour keeps its brightest
// channel, so a tinted surface stays at the level the preset put it at instead
// of drifting towards the accent's own; text and the monochrome icons are left
// alone entirely. Off by default, persists in the config.
bool theme_dynamic_tint(void);
void theme_set_dynamic_tint(bool on);

// --- ink on a fill ---------------------------------------------------------
//
// The accent is light (the lime of the dark theme), so text and icons on an
// accent fill have to be dark to read; on a dark fill they stay as they are.

// The ink that reads on `bg`: on_accent on a light fill, text_primary on a
// dark one -- whichever contrasts more.
lv_color_t theme_ink_on(lv_color_t bg);

// Fills `obj` with `bg` (its main part, default state) and inks the text and
// monochrome icons inside it to match: the ones there now and any created
// later. A fill the theme's normal text already reads on takes the ink off
// again, so a pill can be switched between the accent and a surface with this
// one call. Objects inside that paint their own fill are left to it.
void theme_fill(lv_obj_t *obj, lv_color_t bg);

// The inking alone, for an object whose fill comes from a style
// (theme_style_accent_bg). `on_fill` false takes it off.
void theme_ink_fill(lv_obj_t *obj, bool on_fill);

#endif // THEME_H
