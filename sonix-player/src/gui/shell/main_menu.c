#include "main_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/library/browser.h"
#include "src/gui/library/medialist.h"
#include "src/gui/library/music.h"
#include "src/gui/library/search.h"
#include "src/gui/nowplaying/coverloader.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/shell/components.h"
#include "src/gui/shell/dock.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/morepage.h"
#include "src/gui/shell/playback_model.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/lang.h"
#include "src/system/library/library.h"

#include "lvgl/lvgl.h"

// Home, as the R1 design draws it: a greeting, the record to go back to, the
// last few records played, and shortcuts. Everything else -- streaming,
// spoken audio, the tools -- is one tap further, under More, and the library
// is the dock's second tab.
//
// The page is a single scrolling column; the dock sits over its foot and
// dock_reserve() keeps the last of it clear.

lv_obj_t *main_menu_screen;

#define HOME_COVER 136
#define RECENT_MAX 3
#define RECENT_GAP 14
#define RECENT_SCAN 200 // history entries looked through for three records

static lv_obj_t *page;
static lv_obj_t *greeting;

// Continue listening
static lv_obj_t *resume_card;
static ui_cover_t resume_cover;
static lv_obj_t *resume_title;
static lv_obj_t *resume_artist;
static lv_obj_t *resume_button;
static lv_obj_t *resume_button_icon;
static lv_obj_t *resume_button_label;
static lv_obj_t *start_card;

// Recently played
typedef struct {
	lv_obj_t *tile;
	ui_cover_t cover;
	lv_obj_t *title;
	lv_obj_t *artist;
	char path[512];	   // a track of the record, for its artwork
	char album[256];   // the record, as "Show album" names it; empty for a loose track
	bool cover_wanted; // a request is out for this tile's picture
	bool has_cover;
	cover_image_t image;
} recent_t;

static lv_obj_t *recent_section;
static lv_obj_t *recent_row;
static recent_t recent[RECENT_MAX];
static int recent_count;
static long long recent_revision = -1;
static lv_timer_t *recent_timer;

static int recent_size(void);

// ---------------------------------------------------------------------------
// The greeting
// ---------------------------------------------------------------------------

// By the clock when it has been set, otherwise a greeting that is true at any
// hour: a player whose clock never synced would otherwise wish good morning at
// midnight.
static void greeting_update(void) {
	time_t now = time(NULL);
	struct tm local;
	const char *key = "home_welcome";
	if (localtime_r(&now, &local) && local.tm_year + 1900 >= 2024) {
		key = local.tm_hour < 5 ? "home_evening" : local.tm_hour < 12 ? "home_morning" : local.tm_hour < 18 ? "home_afternoon" : "home_evening";
	}
	lv_label_set_text(greeting, tr(key));
}

// ---------------------------------------------------------------------------
// Continue listening
// ---------------------------------------------------------------------------

static bool tapped(void) { return !player_sheet_drag_active() && !switcher_back_drag_active(); }

static void open_player_cb(lv_event_t *e) {
	(void)e;
	if (tapped()) {
		player_sheet_open(true);
	}
}

// Resume when paused; when it is already playing the same button opens the
// player, so it never does nothing.
static void resume_cb(lv_event_t *e) {
	lv_event_stop_bubbling(e);
	const playback_snapshot_t *s = playback_model();
	if (s->playing) {
		player_sheet_open(true);
	} else {
		playback_cmd_toggle();
	}
}

static void open_library_cb(lv_event_t *e) {
	(void)e;
	screen_history_reset();
	switch_screen_no_history(music_screen);
}

static void resume_update(const playback_snapshot_t *s, unsigned changed) {
	bool loaded = s->loaded;
	lv_obj_set_hidden(resume_card, !loaded);
	lv_obj_set_hidden(start_card, loaded);
	if (!loaded) {
		ui_cover_set(&resume_cover, NULL);
		return;
	}
	if (changed & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_ART)) {
		ui_cover_set(&resume_cover, s->cover);
	}
	if (changed & PLAYBACK_CHANGED_TRACK) {
		lv_label_set_text(resume_title, s->title);
		lv_label_set_text(resume_artist, s->artist);
		lv_obj_set_hidden(resume_artist, !s->artist[0]);
	}
	if (changed & (PLAYBACK_CHANGED_STATE | PLAYBACK_CHANGED_TRACK)) {
		lv_image_set_src(resume_button_icon, s->playing ? &icon_mini_next : &icon_play_small);
		lv_obj_set_hidden(resume_button_icon, s->playing);
		lv_label_set_text(resume_button_label, tr(s->playing ? "home_open_player" : "home_resume"));
	}
}

static void model_cb(const playback_snapshot_t *s, unsigned changed, void *user) {
	(void)user;
	if (changed & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_STATE | PLAYBACK_CHANGED_ART)) {
		resume_update(s, changed);
	}
}

static void build_resume(lv_obj_t *parent) {
	resume_card = ui_box(parent);
	lv_obj_set_size(resume_card, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_add_style(resume_card, &theme_style_card, 0);
	lv_obj_add_style(resume_card, &theme_style_card_pressed, LV_STATE_PRESSED);
	lv_obj_set_style_bg_opa(resume_card, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(resume_card, 0, 0);
	lv_obj_set_style_shadow_width(resume_card, 0, 0);
	lv_obj_set_style_radius(resume_card, UI_RADIUS, 0);
	lv_obj_set_style_pad_all(resume_card, 16, 0);
	lv_obj_set_style_pad_column(resume_card, 18, 0);
	lv_obj_set_flex_flow(resume_card, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(resume_card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_clickable(resume_card, true);
	lv_obj_add_event_cb(resume_card, open_player_cb, LV_EVENT_CLICKED, NULL);
	player_sheet_attach_drag(resume_card, true);

	ui_cover_create(resume_card, HOME_COVER, 10, &resume_cover);
	lv_obj_set_clickable(resume_cover.box, false);

	lv_obj_t *column = ui_box(resume_card);
	lv_obj_set_flex_grow(column, 1);
	lv_obj_set_height(column, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(column, 6, 0);
	lv_obj_set_event_bubble(column, true);

	lv_obj_t *caption = ui_label(column, UI_TEXT_CAPTION, tr("home_continue"));
	lv_obj_add_style(caption, &theme_style_accent_ink, 0);

	resume_title = ui_label(column, UI_TEXT_HEADING, "");
	lv_obj_set_width(resume_title, lv_pct(100));
	lv_label_set_long_mode(resume_title, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_max_height(resume_title, 2 * lv_font_get_line_height(&font_ui_28), 0);

	resume_artist = ui_label(column, UI_TEXT_SUPPORT, "");
	lv_obj_set_width(resume_artist, lv_pct(100));
	lv_label_set_long_mode(resume_artist, LV_LABEL_LONG_MODE_DOTS);
	ui_label_lines(resume_artist, 1);

	resume_button = ui_box(column);
	lv_obj_set_size(resume_button, LV_SIZE_CONTENT, 52);
	lv_obj_set_style_margin_top(resume_button, 8, 0);
	lv_obj_set_style_pad_hor(resume_button, 20, 0);
	lv_obj_set_style_pad_column(resume_button, 10, 0);
	lv_obj_set_style_radius(resume_button, 26, 0);
	lv_obj_add_style(resume_button, &theme_style_accent_bg, 0);
	theme_ink_fill(resume_button, true);
	lv_obj_set_style_bg_opa(resume_button, LV_OPA_COVER, 0);
	lv_obj_set_flex_flow(resume_button, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(resume_button, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_clickable(resume_button, true);
	lv_obj_set_ext_click_area(resume_button, 6);
	ui_press_feedback(resume_button);
	lv_obj_add_event_cb(resume_button, resume_cb, LV_EVENT_CLICKED, NULL);
	resume_button_icon = lv_image_create(resume_button);
	lv_image_set_src(resume_button_icon, &icon_play_small);
	lv_obj_set_style_image_recolor(resume_button_icon, theme()->on_accent, 0);
	lv_obj_set_style_image_recolor_opa(resume_button_icon, LV_OPA_COVER, 0);
	resume_button_label = lv_label_create(resume_button);
	lv_obj_add_style(resume_button_label, &theme_style_on_accent, 0);
	lv_obj_set_style_text_font(resume_button_label, &font_ui_20_bold, 0);
	lv_label_set_text(resume_button_label, tr("home_resume"));

	// Nothing loaded: say so, and point at the library rather than leave a
	// blank card.
	start_card = ui_box(parent);
	lv_obj_set_size(start_card, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_add_style(start_card, &theme_style_card, 0);
	lv_obj_set_style_bg_opa(start_card, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(start_card, 0, 0);
	lv_obj_set_style_shadow_width(start_card, 0, 0);
	lv_obj_set_style_radius(start_card, UI_RADIUS, 0);
	lv_obj_set_style_pad_all(start_card, 20, 0);
	lv_obj_set_style_pad_row(start_card, 8, 0);
	lv_obj_set_flex_flow(start_card, LV_FLEX_FLOW_COLUMN);
	lv_obj_t *caption2 = ui_label(start_card, UI_TEXT_CAPTION, tr("home_continue"));
	lv_obj_add_style(caption2, &theme_style_accent_ink, 0);
	ui_label(start_card, UI_TEXT_HEADING, tr("saver_nothing_playing"));
	lv_obj_t *hint = ui_label(start_card, UI_TEXT_SUPPORT, tr("home_start_hint"));
	lv_obj_set_width(hint, lv_pct(100));
	lv_label_set_long_mode(hint, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_t *open = ui_button(start_card, &icon_nav_library, tr("saver_open_library"), true, open_library_cb, NULL);
	lv_obj_set_style_margin_top(open, 8, 0);
	lv_obj_set_hidden(start_card, true);
}

// ---------------------------------------------------------------------------
// Recently played
// ---------------------------------------------------------------------------

static void recent_drop_cover(int i) {
	recent_t *r = &recent[i];
	coverloader_release(COVERLOADER_HOME_BASE + i);
	if (r->has_cover) {
		ui_cover_set(&r->cover, NULL);
		cover_free(&r->image);
		r->has_cover = false;
	}
	r->cover_wanted = false;
}

static void recent_open_cb(lv_event_t *e) {
	if (!tapped()) {
		return;
	}
	recent_t *r = lv_event_get_user_data(e);
	if (r->album[0]) {
		medialist_open(lv_label_get_text(r->title), LIBRARY_LIST_TRACKS, LIBRARY_FILTER_ALBUM, r->album);
		return;
	}
	// A track with no album tag: its folder, where it can be played from.
	char dir[512];
	snprintf(dir, sizeof(dir), "%s", r->path);
	char *slash = strrchr(dir, '/');
	if (slash) {
		*slash = '\0';
		browser_open_dir_public(dir);
	}
}

// Collects the finished pictures; stops itself once every tile has its answer.
static void recent_timer_cb(lv_timer_t *timer) {
	bool pending = false;
	for (int i = 0; i < recent_count; i++) {
		recent_t *r = &recent[i];
		if (!r->cover_wanted) {
			continue;
		}
		bool finished = false;
		cover_image_t image;
		if (coverloader_take(COVERLOADER_HOME_BASE + i, &image, &finished)) {
			r->image = image;
			r->has_cover = true;
			r->cover_wanted = false;
			ui_cover_set(&r->cover, &r->image.dsc);
		} else if (finished) {
			r->cover_wanted = false;
		} else {
			pending = true;
		}
	}
	if (!pending) {
		lv_timer_pause(timer);
	}
}

static bool recent_has(const char *album, const char *path) {
	for (int i = 0; i < recent_count; i++) {
		if (album[0] ? strcmp(recent[i].album, album) == 0 : strcmp(recent[i].path, path) == 0) {
			return true;
		}
	}
	return false;
}

// The last few distinct records, newest first. Read again only when the
// history has grown since.
static void recent_refresh(void) {
	long long revision = library_history_revision();
	if (revision == recent_revision) {
		return;
	}
	recent_revision = revision;

	for (int i = 0; i < recent_count; i++) {
		recent_drop_cover(i);
	}
	recent_count = 0;

	library_history_item_t *items = NULL;
	int n = library_history_items(&items);
	for (int k = n - 1; k >= 0 && k >= n - RECENT_SCAN && recent_count < RECENT_MAX; k--) {
		char path[512], name[256], album[256], artist[256];
		if (!library_history_entry(items[k].id, path, sizeof(path), name, sizeof(name))) {
			continue;
		}
		if (!library_track_album_value(path, album, sizeof(album))) {
			album[0] = '\0';
		}
		if (recent_has(album, path)) {
			continue;
		}
		recent_t *r = &recent[recent_count];
		snprintf(r->path, sizeof(r->path), "%s", path);
		snprintf(r->album, sizeof(r->album), "%s", album);
		char shown[256];
		if (!album[0] || !library_track_album(path, shown, sizeof(shown))) {
			snprintf(shown, sizeof(shown), "%s", name);
		}
		lv_label_set_text(r->title, shown);
		library_history_entry_artist(items[k].id, artist, sizeof(artist));
		lv_label_set_text(r->artist, artist);
		recent_count++;
	}
	free(items);

	for (int i = 0; i < RECENT_MAX; i++) {
		lv_obj_set_hidden(recent[i].tile, i >= recent_count);
		if (i < recent_count) {
			ui_cover_set(&recent[i].cover, NULL);
			coverloader_request(COVERLOADER_HOME_BASE + i, recent[i].path, recent_size());
			recent[i].cover_wanted = true;
		}
	}
	lv_obj_set_hidden(recent_section, recent_count == 0);
	lv_obj_set_hidden(recent_row, recent_count == 0);
	if (recent_count > 0) {
		lv_timer_resume(recent_timer);
	}
}

static void build_recent(lv_obj_t *parent) {
	recent_section = ui_section(parent, tr("home_recent"), NULL, NULL, NULL);
	lv_obj_set_style_margin_top(recent_section, 10, 0);

	recent_row = ui_box(parent);
	lv_obj_set_size(recent_row, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(recent_row, LV_FLEX_FLOW_ROW);
	lv_obj_set_style_pad_column(recent_row, RECENT_GAP, 0);

	int size = recent_size();
	for (int i = 0; i < RECENT_MAX; i++) {
		recent_t *r = &recent[i];
		r->tile = ui_box(recent_row);
		lv_obj_set_size(r->tile, size, LV_SIZE_CONTENT);
		lv_obj_set_flex_flow(r->tile, LV_FLEX_FLOW_COLUMN);
		lv_obj_set_style_pad_row(r->tile, 6, 0);
		lv_obj_set_clickable(r->tile, true);
		lv_obj_set_event_bubble(r->tile, true);
		ui_press_feedback(r->tile);
		lv_obj_add_event_cb(r->tile, recent_open_cb, LV_EVENT_CLICKED, r);
		ui_cover_create(r->tile, size, 8, &r->cover);
		lv_obj_set_clickable(r->cover.box, false);
		r->title = ui_label(r->tile, UI_TEXT_BODY, "");
		lv_obj_set_width(r->title, lv_pct(100));
		lv_label_set_long_mode(r->title, LV_LABEL_LONG_MODE_DOTS);
		ui_label_lines(r->title, 1);
		r->artist = ui_label(r->tile, UI_TEXT_SUPPORT, "");
		lv_obj_set_width(r->artist, lv_pct(100));
		lv_label_set_long_mode(r->artist, LV_LABEL_LONG_MODE_DOTS);
		ui_label_lines(r->artist, 1);
		lv_obj_set_hidden(r->tile, true);
	}
	lv_obj_set_hidden(recent_section, true);
	lv_obj_set_hidden(recent_row, true);
	recent_timer = lv_timer_create(recent_timer_cb, 120, NULL);
	lv_timer_pause(recent_timer);
}

// ---------------------------------------------------------------------------
// Shortcuts
// ---------------------------------------------------------------------------

static void favourites_cb(lv_event_t *e) {
	(void)e;
	medialist_open(tr("favourites"), LIBRARY_LIST_FAVOURITES, LIBRARY_FILTER_NONE, NULL);
}

static void folders_cb(lv_event_t *e) {
	(void)e;
	switch_screen(browser_screen);
}

static void more_cb(lv_event_t *e) {
	(void)e;
	switch_screen(morepage_screen);
}

static void search_cb(lv_event_t *e) {
	(void)e;
	search_open();
}

static void build_shortcuts(lv_obj_t *parent) {
	lv_obj_t *row = ui_box(parent);
	lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_style_margin_top(row, 8, 0);
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
	lv_obj_set_style_pad_column(row, 10, 0);
	lv_obj_t *chips[] = {
		ui_chip(row, &icon_heart_outline, tr("favourites"), favourites_cb, NULL),
		ui_chip(row, &icon_folder, tr("home_folders"), folders_cb, NULL),
		ui_chip(row, &icon_grid, tr("more"), more_cb, NULL),
	};
	for (size_t i = 0; i < sizeof(chips) / sizeof(chips[0]); i++) {
		lv_obj_set_flex_grow(chips[i], 1);
		lv_obj_set_height(chips[i], 56);
		lv_obj_set_style_radius(chips[i], 28, 0);
	}
}

// ---------------------------------------------------------------------------

static void loaded_cb(lv_event_t *e) {
	(void)e;
	greeting_update();
	recent_refresh();
}

void main_menu_init(gui_config_t *cfg) {
	lv_obj_add_style(main_menu_screen, &theme_style_screen, 0);
	lv_obj_set_scrollable(main_menu_screen, false);

	page = ui_box(main_menu_screen);
	lv_obj_set_size(page, cfg->screen_width, cfg->screen_height - cfg->top_bar_height);
	lv_obj_set_pos(page, 0, cfg->top_bar_height);
	lv_obj_set_style_pad_hor(page, UI_MARGIN, 0);
	lv_obj_set_style_pad_top(page, 8, 0);
	lv_obj_set_style_pad_row(page, 12, 0);
	lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_scrollable(page, true);
	lv_obj_set_scroll_dir(page, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_OFF);
	dock_reserve(page);
	player_sheet_attach_drag(page, true);

	lv_obj_t *head = ui_box(page);
	lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
	greeting = ui_label(head, UI_TEXT_TITLE, "");
	lv_obj_set_style_text_font(greeting, &font_ui_36_bold, 0);
	lv_obj_align(greeting, LV_ALIGN_TOP_LEFT, 0, 0);
	lv_obj_t *search = ui_icon_button(head, &icon_search, 56, UI_BUTTON_PLAIN, search_cb, NULL);
	lv_obj_align(search, LV_ALIGN_TOP_RIGHT, 12, -6);
	lv_obj_t *tagline = ui_label(head, UI_TEXT_SUPPORT, tr("home_tagline"));
	lv_obj_align(tagline, LV_ALIGN_TOP_LEFT, 0, 48);

	build_resume(page);
	build_recent(page);
	build_shortcuts(page);

	greeting_update();
	playback_model_subscribe(model_cb, NULL);
	lv_obj_add_event_cb(main_menu_screen, loaded_cb, LV_EVENT_SCREEN_LOADED, NULL);
}

// Three across the column, with the gaps between them.
static int recent_size(void) {
	int32_t width = lv_display_get_horizontal_resolution(lv_display_get_default()) - 2 * UI_MARGIN;
	return (width - (RECENT_MAX - 1) * RECENT_GAP) / RECENT_MAX;
}
