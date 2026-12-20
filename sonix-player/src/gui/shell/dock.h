#ifndef DOCK_H
#define DOCK_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include "src/gui/shell/gui.h"

// The dock: the persistent mini-player and, under it, the Home / Library /
// Settings bar. It sits at the bottom of the browsing pages and nowhere else
// -- not over Now Playing, the screensaver, a page with its keyboard open, a
// game or a deep settings form, where it would compete with the task.
//
// The mini-player shows cover, title, artist, play/pause and next; tapping the
// text opens Now Playing, and the two buttons only do what they say. With
// nothing loaded it is left out and its space goes back to the page.

typedef enum {
	DOCK_TAB_HOME,
	DOCK_TAB_LIBRARY,
	DOCK_TAB_SETTINGS,
} dock_tab_t;

// Before player_init: the player sheet must be stacked above the dock.
void dock_init(gui_config_t *cfg);

// Shows the dock on `screen` (a browsing page), as tab `tab`'s territory.
void dock_allow(lv_obj_t *screen, dock_tab_t tab);

// A scrolling container on an allowed page: it gets bottom padding equal to
// the dock while the dock is up, so its last row can scroll clear of it.
void dock_reserve(lv_obj_t *scroller);

// Re-evaluates visibility: after a page change, the player sheet moving, the
// screensaver, a keyboard. Cheap and idempotent.
void dock_sync(void);

// Hides the dock while `on` regardless of the page (a modal, a keyboard).
// Counted, so nested suppressions unwind correctly.
void dock_suppress(bool on);

// The height the dock currently takes from the bottom of the screen; 0 when
// hidden.
int dock_height(void);

#endif // DOCK_H
