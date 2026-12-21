#ifndef COMPONENTS_H
#define COMPONENTS_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include "src/gui/shell/theme.h"

// The Sonix R1 component set: the pieces the redesigned screens are built
// from, so the screensaver, Now Playing, the mini-player and the library all
// share one transport geometry, one row, one chip and one sheet. Sizes and
// timings come from the design tokens in theme.h; colours from the shared
// styles, so a theme change repaints them for free.
//
// Settings pages keep using settingsrow.h, which these complement.

// A plain container: no background, border, padding or scrolling.
lv_obj_t *ui_box(lv_obj_t *parent);

// A text label in one of the token type roles.
typedef enum {
	UI_TEXT_TITLE,	 // 32 px, track title on playback surfaces
	UI_TEXT_HEADING, // 28 px, page headings
	UI_TEXT_BODY,	 // 22 px
	UI_TEXT_BODY_STRONG,
	UI_TEXT_SUPPORT, // 16-18 px secondary text
	UI_TEXT_CAPTION, // 14 px, quiet
} ui_text_role_t;
lv_obj_t *ui_label(lv_obj_t *parent, ui_text_role_t role, const char *text);

// Holds a label to `lines` lines of its own font, cut with an ellipsis after
// that. A label set to LV_LABEL_LONG_MODE_DOTS whose height follows its text
// never cuts anything -- it wraps and grows out of its row instead -- so every
// name that can be long (a track, an artist, a device) goes through this.
// Set the font first.
void ui_label_lines(lv_obj_t *label, int lines);

// A round button holding a single glyph.
typedef enum {
	UI_BUTTON_PLAIN,   // transparent until pressed
	UI_BUTTON_SURFACE, // elevated fill
	UI_BUTTON_ACCENT,  // accent fill, on-accent glyph
} ui_button_kind_t;
lv_obj_t *ui_icon_button(lv_obj_t *parent, const lv_image_dsc_t *icon, int size, ui_button_kind_t kind,
						 lv_event_cb_t cb, void *user);
void ui_icon_button_set_icon(lv_obj_t *button, const lv_image_dsc_t *icon);
void ui_set_enabled(lv_obj_t *obj, bool enabled);

// A 60 px pill button with optional leading glyph. Accent or elevated.
lv_obj_t *ui_button(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *text, bool accent, lv_event_cb_t cb,
					void *user);

// A small rounded chip: "Queue · 12", a filter, a shortcut.
lv_obj_t *ui_chip(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *text, lv_event_cb_t cb, void *user);
void ui_chip_set_text(lv_obj_t *chip, const char *text);
void ui_chip_set_active(lv_obj_t *chip, bool active);

// Previous / play-pause / next at the R1 transport geometry: 96 px skip
// targets around a 104 px accent play target. Every playback surface uses
// this, so the buttons are where the thumb expects them on all of them.
typedef struct {
	lv_obj_t *row;
	lv_obj_t *prev;
	lv_obj_t *play;
	lv_obj_t *next;
} ui_transport_t;
void ui_transport_create(lv_obj_t *parent, ui_transport_t *out);
void ui_transport_set_playing(ui_transport_t *t, bool playing);
void ui_transport_set_skips(ui_transport_t *t, bool enabled);
// On a book or podcast the skips are labelled time jumps, not track skips.
// Pass 0, 0 to go back to the track glyphs.
void ui_transport_set_jumps(ui_transport_t *t, int back_seconds, int forward_seconds);

// A thin progress bar with elapsed / total under it.
typedef struct {
	lv_obj_t *box;
	lv_obj_t *bar;
	lv_obj_t *elapsed;
	lv_obj_t *total;
} ui_progress_t;
void ui_progress_create(lv_obj_t *parent, ui_progress_t *out);
void ui_progress_set(ui_progress_t *p, double position, double duration);

// A square cover with a deliberate placeholder (never a broken image).
// `size` is the side in pixels.
typedef struct {
	lv_obj_t *box;
	lv_obj_t *image;
	lv_obj_t *placeholder;
	int size;
} ui_cover_t;
void ui_cover_create(lv_obj_t *parent, int size, int radius, ui_cover_t *out);
// Shows `cover` scaled to fill the square (cropping), or the placeholder for NULL.
void ui_cover_set(ui_cover_t *c, const lv_image_dsc_t *cover);

// A two-line list row: optional leading cover, title, subtitle, optional
// trailing glyph. The row itself is the tap target.
typedef struct {
	lv_obj_t *row;
	lv_obj_t *title;
	lv_obj_t *subtitle;
	lv_obj_t *trailing;
} ui_row_t;
void ui_row_create(lv_obj_t *parent, ui_row_t *out, const lv_image_dsc_t *trailing_icon, lv_event_cb_t cb,
				   void *user);
// The current item: background, weight and an accent glyph, never colour alone.
void ui_row_set_current(ui_row_t *r, bool current);

// A bottom sheet over `parent`, with a grab handle, a heading row and a close
// button. Content goes in `body`, which scrolls. It slides in over 160 ms.
typedef struct {
	lv_obj_t *scrim;
	lv_obj_t *sheet;
	lv_obj_t *title;
	lv_obj_t *subtitle;
	lv_obj_t *close;
	lv_obj_t *body;
	lv_obj_t *footer;
	void (*on_close)(void);
} ui_sheet_t;
void ui_sheet_create(lv_obj_t *parent, ui_sheet_t *out, int height, const char *title);
void ui_sheet_open(ui_sheet_t *s);
void ui_sheet_close(ui_sheet_t *s);
bool ui_sheet_is_open(const ui_sheet_t *s);

// A calm, actionable empty state: glyph, one line, a sentence, one button.
lv_obj_t *ui_empty_state(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *title, const char *body,
						 const char *action, lv_event_cb_t cb, void *user);

// A section heading with an optional trailing link ("See all").
lv_obj_t *ui_section(lv_obj_t *parent, const char *title, const char *link, lv_event_cb_t cb, void *user);

// Gives every pressable object the 80 ms press feedback.
void ui_press_feedback(lv_obj_t *obj);

#endif // COMPONENTS_H
