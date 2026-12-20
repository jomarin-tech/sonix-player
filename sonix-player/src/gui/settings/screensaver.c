#include "screensaver.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "lvgl/lvgl.h"

#include "src/gui/fonts/fonts.h"
#include "src/gui/library/music.h"
#include "src/gui/nowplaying/cover.h"
#include "src/gui/nowplaying/coverloader.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/nowplaying/trackmenu.h"
#include "src/gui/shell/clocklabel.h"
#include "src/gui/shell/components.h"
#include "src/gui/shell/dock.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/playback_model.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/system/core/config.h"
#include "src/system/core/lang.h"
#include "src/system/device/power.h"
#include "src/system/device/screensaverpics.h"
#include "src/system/library/library.h"
#include "src/system/playback/device_state.h"

// ---------------------------------------------------------------------------
// The playback screensaver
//
// What the panel shows when it lights back up while music is loaded: the
// cover, the title, the progress, and previous / play-pause / next that work
// straight away. Power then Next is one track skipped; Power, Queue, a row is
// one particular track chosen -- without passing through Now Playing and
// without losing the page underneath, which a swipe up returns to unchanged.
//
// Layout (480 x 800, top to bottom): a status line, the cover (shrinking when
// the title needs two lines so nothing below it moves), title and artist,
// progress, the transport cluster, the Queue chip, and the swipe hint.
// ---------------------------------------------------------------------------

#define DRAG_ENGAGE_PX 8
#define DISMISS_ANIM_MS 180

#define COVER_TOP 64
#define COVER_MAX 340
#define COVER_MIN 200
#define META_BOTTOM 500
#define PROGRESS_Y 512
#define TRANSPORT_Y 572
#define CHIP_Y 690
#define HINT_Y 752
#define QUEUE_ROWS 40
#define TITLE_W 380

static lv_obj_t *saver;
static lv_obj_t *backdrop_img; // a picture from the card, in Images mode
static lv_obj_t *backdrop_dim;
static lv_obj_t *status_time;
static lv_obj_t *status_battery;
static lv_obj_t *date_label;
static lv_obj_t *source_label;
static ui_cover_t cover;
static lv_obj_t *meta;
static lv_obj_t *title_label;
static lv_obj_t *artist_label;
static lv_obj_t *heart_btn;
static ui_progress_t progress;
static ui_transport_t transport;
static lv_obj_t *queue_chip;
static lv_obj_t *hint;
static lv_obj_t *hint_label;
static lv_obj_t *playing_group; // everything that needs a loaded track
static lv_obj_t *empty_box;
static lv_obj_t *lock_box;
static lv_timer_t *clock_timer;

static ui_sheet_t queue_sheet;
typedef struct {
	ui_row_t row;
	int index;
} queue_row_t;
static queue_row_t queue_rows[QUEUE_ROWS];
static lv_obj_t *queue_more;
static unsigned queue_shown_revision;
static int queue_shown_index = -2;
// The first index the sheet lists. Fixed while the sheet is open, so a tapped
// row stays under the finger and simply becomes the highlighted one.
static int queue_first;

static bool enabled;
static bool touch_lock;
static bool locked;
static bool reshow_after_queue;
static int screen_w, screen_h;

// ---------------------------------------------------------------------------
// Pictures from the card (Images mode)
//
// One of the JPEGs in the card's Screensaver folder, a different one each time
// the screen lights up, drawn full screen and dimmed behind the controls.
// Nothing is decoded on this thread: the next picture is asked of the cover
// loader as the panel goes dark and is waiting by the time it comes back.
// ---------------------------------------------------------------------------

#define PICTURE_STRIP_H 250

static screensaver_source_t source;
static cover_image_t image_pic, image_strip;
static char image_file[512];
static cover_image_t next_pic, next_strip;
static char next_file[512];
static bool next_ready;
static bool next_pending;

bool screensaver_is_visible(void) { return saver && !lv_obj_is_hidden(saver); }
bool screensaver_get_enabled(void) { return enabled; }
screensaver_source_t screensaver_source(void) { return source; }
bool screensaver_touch_lock(void) { return touch_lock; }

void screensaver_set_touch_lock(bool on) {
	touch_lock = on;
	config_set_bool("screen", "touch_lock", on);
	config_save();
}

static void request_next(void);
static void drop_next(void);

void screensaver_set_source(screensaver_source_t chosen) {
	source = chosen == SCREENSAVER_SOURCE_IMAGES ? SCREENSAVER_SOURCE_IMAGES : SCREENSAVER_SOURCE_ALBUM;
	config_set_int("screen", "screensaver_source", (int)source);
	config_save();
	if (source == SCREENSAVER_SOURCE_IMAGES) {
		request_next();
	} else {
		drop_next();
	}
}

void screensaver_set_card_root(const char *root) { screensaverpics_set_root(root); }

bool screensaver_has_images(void) { return screensaverpics_any(screen_w, screen_h); }

static void request_next(void) {
	if (source != SCREENSAVER_SOURCE_IMAGES || next_ready || next_pending) {
		return;
	}
	char chosen[sizeof(next_file)];
	if (!screensaverpics_pick(image_file, screen_w, screen_h, chosen, sizeof(chosen))) {
		return;
	}
	snprintf(next_file, sizeof(next_file), "%s", chosen);
	next_pending = true;
	coverloader_request_screensaver(next_file, screen_w, screen_h, screen_w, PICTURE_STRIP_H);
}

static void collect_next(void) {
	if (!next_pending) {
		return;
	}
	bool finished = false;
	cover_image_t pic = {0}, strip = {0};
	bool found = coverloader_take_screensaver(&pic, &strip, &finished);
	if (!finished) {
		return;
	}
	next_pending = false;
	if (!found) {
		next_file[0] = '\0';
		return;
	}
	cover_free(&next_pic);
	cover_free(&next_strip);
	next_pic = pic;
	next_strip = strip;
	next_ready = true;
}

static void drop_next(void) {
	if (next_pending) {
		coverloader_release_screensaver();
		next_pending = false;
	}
	cover_free(&next_pic);
	cover_free(&next_strip);
	next_ready = false;
	next_file[0] = '\0';
}

static void drop_image(void) {
	if (backdrop_img) {
		lv_image_set_src(backdrop_img, NULL);
	}
	cover_free(&image_pic);
	cover_free(&image_strip);
	image_file[0] = '\0';
}

// Off the screen first, then free: LVGL keeps drawing from the buffer it was
// given.
static void promote_next(void) {
	if (!next_ready) {
		return;
	}
	lv_image_set_src(backdrop_img, NULL);
	cover_free(&image_pic);
	cover_free(&image_strip);
	image_pic = next_pic;
	image_strip = next_strip;
	snprintf(image_file, sizeof(image_file), "%s", next_file);
	memset(&next_pic, 0, sizeof(next_pic));
	memset(&next_strip, 0, sizeof(next_strip));
	next_ready = false;
	next_file[0] = '\0';
}

void screensaver_set_enabled(bool on) {
	enabled = on;
	config_set_bool("screen", "screensaver", on);
	config_save();
	if (!on) {
		if (screensaver_is_visible()) {
			screensaver_hide();
		} else {
			drop_next();
		}
	}
}

// ---------------------------------------------------------------------------
// what it shows
// ---------------------------------------------------------------------------

static void refresh_status(void) {
	clocklabel_refresh(status_time);
	device_state_t state;
	device_state_refresh_battery();
	device_state_get(&state);
	lv_label_set_text_fmt(status_battery, "%s%%%s", state.battery_percent, state.battery_charging ? " +" : "");

	// "MONDAY, 21 DEC" -- the weekday and month names come from the language
	// file where it has them.
	static const char *const DAYS[7] = {"day_sunday", "day_monday", "day_tuesday", "day_wednesday",
										"day_thursday", "day_friday", "day_saturday"};
	static const char *const MONTHS[12] = {"podcast_january", "podcast_february", "podcast_march",
										   "podcast_april", "podcast_may", "podcast_june",
										   "podcast_july", "podcast_august", "podcast_september",
										   "podcast_october", "podcast_november", "podcast_december"};
	time_t now = time(NULL);
	struct tm t;
	if (localtime_r(&now, &t)) {
		char text[96];
		snprintf(text, sizeof(text), "%s, %d %.3s", tr(DAYS[t.tm_wday % 7]), t.tm_mday, tr(MONTHS[t.tm_mon % 12]));
		for (char *p = text; *p; p++) {
			if (*p >= 'a' && *p <= 'z') *p -= 32;
		}
		lv_label_set_text(date_label, text);
	}
}

// Two lines at most for the title: measured, and cut with an ellipsis beyond.
// Returns the height it takes so the cover can give way.
static int set_title(const char *text) {
	const lv_font_t *font = &font_ui_32;
	lv_point_t size;
	lv_text_get_size(&size, text, font, 0, 0, TITLE_W, LV_TEXT_FLAG_NONE);
	int line = lv_font_get_line_height(font);
	int lines = (size.y + line / 2) / line;
	lv_label_set_text(title_label, text);
	if (lines > 2) {
		lv_label_set_long_mode(title_label, LV_LABEL_LONG_MODE_DOTS);
		lv_obj_set_height(title_label, line * 2);
		lines = 2;
	} else {
		lv_label_set_long_mode(title_label, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_height(title_label, LV_SIZE_CONTENT);
	}
	return lines < 1 ? line : line * lines;
}

static void set_cover_size(int size) {
	if (size == cover.size) {
		return;
	}
	cover.size = size;
	lv_obj_set_size(cover.box, size, size);
	lv_obj_set_size(cover.image, size, size);
	lv_obj_set_pos(cover.box, (screen_w - size) / 2, COVER_TOP);
}

static void refresh_heart(const playback_snapshot_t *s) {
	bool fav = !s->live && s->path[0] && library_fav_contains(s->path);
	ui_icon_button_set_icon(heart_btn, fav ? &icon_heart_filled : &icon_heart_outline);
	lv_obj_set_style_image_recolor(lv_obj_get_child(heart_btn, 0), fav ? theme()->accent : theme()->text_secondary, 0);
	lv_obj_set_hidden(heart_btn, s->live || !s->path[0]);
}

static void refresh_track(const playback_snapshot_t *s) {
	bool loaded = s->loaded;
	lv_obj_set_hidden(playing_group, !loaded);
	lv_obj_set_hidden(empty_box, loaded);
	lv_obj_set_hidden(queue_chip, !loaded || s->live);
	if (!loaded) {
		return;
	}

	int title_h = set_title(s->title[0] ? s->title : tr("saver_unknown_track"));
	lv_label_set_text(artist_label, s->artist[0] ? s->artist : "");
	lv_obj_set_hidden(artist_label, !s->artist[0]);
	refresh_heart(s);

	// The block above the progress bar is anchored at its bottom, so a second
	// title line pushes it up and the cover gives way -- the controls below
	// never move.
	int artist_h = s->artist[0] ? lv_font_get_line_height(&font_ui_22) + 4 : 0;
	int meta_h = title_h + artist_h;
	lv_obj_set_height(meta, meta_h);
	lv_obj_set_y(meta, META_BOTTOM - meta_h);
	int size = META_BOTTOM - meta_h - 24 - COVER_TOP;
	set_cover_size(size > COVER_MAX ? COVER_MAX : (size < COVER_MIN ? COVER_MIN : size));

	lv_label_set_text(source_label, s->live ? tr("saver_source_radio")
										   : (s->spoken ? tr("saver_source_spoken") : tr("saver_source_local")));

	ui_transport_set_jumps(&transport, s->spoken ? s->jump_back : 0, s->spoken ? s->jump_forward : 0);
	// Skips with nowhere to go are disabled only when there truly is nothing:
	// the engine decides what happens at the ends of the queue.
	ui_transport_set_skips(&transport, s->live || s->spoken || s->queue_count > 0);
	lv_obj_set_hidden(progress.box, s->live);
}

static void refresh_art(const playback_snapshot_t *s) {
	if (source == SCREENSAVER_SOURCE_IMAGES && image_pic.pixels) {
		lv_image_set_src(backdrop_img, &image_pic.dsc);
		lv_obj_set_hidden(backdrop_img, false);
		lv_obj_set_hidden(backdrop_dim, false);
	} else {
		lv_image_set_src(backdrop_img, NULL);
		lv_obj_set_hidden(backdrop_img, true);
		lv_obj_set_hidden(backdrop_dim, true);
	}
	ui_cover_set(&cover, s->loaded ? s->cover : NULL);
	if (cover.placeholder) {
		lv_image_set_src(cover.placeholder, s->live ? &icon_radio_player : &icon_music_note);
	}
}

static void refresh_queue_chip(const playback_snapshot_t *s) {
	char text[64];
	snprintf(text, sizeof(text), "%s  ·  %d", tr("saver_queue"), s->queue_count);
	ui_chip_set_text(queue_chip, text);
}

static void queue_rebuild(void);

static void refresh_lock(void) {
	bool controls = !locked;
	lv_obj_t *targets[] = {transport.prev, transport.play, transport.next, queue_chip, heart_btn};
	for (size_t i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
		// Not clickable rather than disabled: a press then lands on the saver
		// itself, where the unlock swipe lives.
		lv_obj_set_clickable(targets[i], controls);
		lv_obj_set_style_opa(targets[i], controls ? LV_OPA_COVER : LV_OPA_40, 0);
	}
	lv_obj_set_hidden(lock_box, !locked);
	lv_obj_set_hidden(hint, locked);
}

static void model_cb(const playback_snapshot_t *s, unsigned changes, void *user) {
	(void)user;
	if (!screensaver_is_visible()) {
		return;
	}
	if (changes & PLAYBACK_CHANGED_TRACK) {
		refresh_track(s);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_ART)) {
		refresh_art(s);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_STATE)) {
		ui_transport_set_playing(&transport, s->playing);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_POSITION)) {
		ui_progress_set(&progress, s->position, s->duration);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_QUEUE)) {
		refresh_queue_chip(s);
		if (ui_sheet_is_open(&queue_sheet)) {
			queue_rebuild();
		}
	}
}

static void refresh_all(void) {
	playback_model_kick();
	const playback_snapshot_t *s = playback_model();
	refresh_status();
	refresh_track(s);
	refresh_art(s);
	ui_transport_set_playing(&transport, s->playing);
	ui_progress_set(&progress, s->position, s->duration);
	refresh_queue_chip(s);
	refresh_lock();
}

static void clock_timer_cb(lv_timer_t *timer) {
	(void)timer;
	collect_next();
	if (screensaver_is_visible()) {
		refresh_status();
	}
}

// ---------------------------------------------------------------------------
// The queue sheet
//
// The current track and what comes after it, over the screensaver. A tap on a
// row makes it the playing track and the sheet stays put, the new row
// highlighted; Close goes back to the controls; Manage queue opens the full
// editor and comes back here afterwards.
// ---------------------------------------------------------------------------

static void queue_row_cb(lv_event_t *e) {
	queue_row_t *row = lv_event_get_user_data(e);
	if (row->index >= 0) {
		playback_cmd_play_index(row->index);
	}
}

static void queue_rebuild(void) {
	const playback_snapshot_t *s = playback_model();
	int count = s->queue_count;
	int current = s->queue_index;
	queue_shown_revision = s->queue_revision;
	queue_shown_index = current;

	char sub[96];
	if (count > 0) {
		snprintf(sub, sizeof(sub), "%d %s", count, tr(count == 1 ? "saver_track" : "saver_tracks"));
	} else {
		sub[0] = '\0';
	}
	lv_label_set_text(queue_sheet.subtitle, sub);

	// From the playing track onwards: what is coming is what this sheet is for.
	// Re-anchored only when the current track has left the window.
	if (current >= 0 && (current < queue_first || current >= queue_first + QUEUE_ROWS)) {
		queue_first = current;
	}
	int first = queue_first;
	int shown = 0;
	for (int i = 0; i < QUEUE_ROWS; i++) {
		queue_row_t *row = &queue_rows[i];
		int index = first + i;
		char path[512], title[256], artist[256];
		if (index >= count || !playlist_path_at(index, path, sizeof(path))) {
			row->index = -1;
			lv_obj_set_hidden(row->row.row, true);
			continue;
		}
		if (!library_track_names(path, title, sizeof(title), artist, sizeof(artist))) {
			const char *slash = strrchr(path, '/');
			snprintf(title, sizeof(title), "%.250s", slash ? slash + 1 : path);
			char *dot = strrchr(title, '.');
			if (dot && dot != title) *dot = '\0';
			artist[0] = '\0';
		}
		bool is_current = index == current;
		char subtitle[300];
		if (is_current) {
			snprintf(subtitle, sizeof(subtitle), "%s%s%s", tr(s->playing ? "saver_playing" : "saver_paused"),
					 artist[0] ? "  ·  " : "", artist);
		} else {
			snprintf(subtitle, sizeof(subtitle), "%s", artist);
		}
		row->index = index;
		lv_label_set_text(row->row.title, title);
		lv_label_set_text(row->row.subtitle, subtitle);
		ui_row_set_current(&row->row, is_current);
		lv_obj_set_hidden(row->row.trailing, !is_current);
		lv_obj_set_hidden(row->row.row, false);
		shown++;
	}
	int rest = count - first - shown;
	if (rest > 0) {
		lv_label_set_text_fmt(queue_more, tr("saver_more_in_queue"), rest);
		lv_obj_set_hidden(queue_more, false);
	} else {
		lv_obj_set_hidden(queue_more, true);
	}
}

static void queue_open_cb(lv_event_t *e) {
	(void)e;
	if (locked) {
		return;
	}
	const playback_snapshot_t *s = playback_model();
	queue_first = s->queue_index < 0 ? 0 : s->queue_index;
	queue_rebuild();
	lv_obj_scroll_to_y(queue_sheet.body, 0, LV_ANIM_OFF);
	ui_sheet_open(&queue_sheet);
}

static void queue_screen_unloaded_cb(lv_event_t *e) {
	(void)e;
	if (reshow_after_queue) {
		reshow_after_queue = false;
		screensaver_show();
	}
}

static void finish_hide(void);

static void manage_queue_cb(lv_event_t *e) {
	(void)e;
	// The full editor, with the screensaver recorded as the caller: leaving the
	// editor brings the screensaver back rather than whatever was underneath.
	lv_obj_set_hidden(queue_sheet.scrim, true);
	// The queue page is built after this one, so the hook goes on at first use.
	static bool hooked;
	if (!hooked && queue_screen) {
		lv_obj_add_event_cb(queue_screen, queue_screen_unloaded_cb, LV_EVENT_SCREEN_UNLOADED, NULL);
		hooked = true;
	}
	reshow_after_queue = true;
	finish_hide();
	trackmenu_open_queue();
	// Opened from here, not from the player: Back pops to the page that was
	// underneath, and the unload hook above puts the screensaver over it.
	switcher_set_player_return(NULL);
}

// ---------------------------------------------------------------------------
// raising and dismissing
// ---------------------------------------------------------------------------

static void anim_y_cb(void *obj, int32_t v) { lv_obj_set_y((lv_obj_t *)obj, v); }

void screensaver_show(void) {
	if (!saver || !enabled || screensaver_is_visible()) {
		return;
	}
	collect_next();
	promote_next();
	locked = touch_lock;
	lv_obj_set_hidden(queue_sheet.scrim, true);
	lv_anim_delete(saver, anim_y_cb);
	lv_obj_set_y(saver, 0);
	lv_obj_set_hidden(saver, false);
	lv_obj_move_foreground(saver);
	refresh_all();
	lv_timer_resume(clock_timer);
	dock_sync();
}

static void finish_hide(void) {
	lv_obj_set_hidden(saver, true);
	lv_obj_set_y(saver, 0);
	lv_timer_pause(clock_timer);
	// Let go of the player's pixels and of the picture owned here.
	ui_cover_set(&cover, NULL);
	drop_image();
	drop_next();
	power_notify_activity();
	dock_sync();
}

static bool sliding_out;

static void slide_done_cb(lv_anim_t *a) {
	(void)a;
	if (sliding_out) {
		finish_hide();
	} else {
		lv_obj_set_y(saver, 0);
	}
}

static void slide_to(int y) {
	lv_anim_delete(saver, anim_y_cb);
	sliding_out = (y != 0);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, saver);
	lv_anim_set_exec_cb(&a, anim_y_cb);
	lv_anim_set_values(&a, lv_obj_get_y(saver), y);
	lv_anim_set_duration(&a, DISMISS_ANIM_MS);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_set_completed_cb(&a, slide_done_cb);
	lv_anim_start(&a);
}

bool screensaver_prepare(void) {
	if (!saver || !enabled) {
		return false;
	}
	bool waking = power_screen_is_on();
	if (screensaver_is_visible()) {
		collect_next();
		if (waking) {
			promote_next();
			// A new wake is a new guard: touch lock comes back on.
			locked = touch_lock;
		}
		refresh_all();
	} else {
		screensaver_show();
	}
	if (!waking) {
		request_next();
	}
	return screensaver_is_visible();
}

void screensaver_release_artwork(void) {
	if (!cover.image) {
		return;
	}
	// Nothing here may still point at the player's buffers when it frees them;
	// the model's ART change puts the next cover up.
	ui_cover_set(&cover, NULL);
}

void screensaver_hide(void) {
	if (!saver || !screensaver_is_visible()) {
		return;
	}
	slide_to(-screen_h);
}

static void open_library_cb(lv_event_t *e) {
	(void)e;
	finish_hide();
	switch_screen(music_screen);
}

static void heart_cb(lv_event_t *e) {
	(void)e;
	const playback_snapshot_t *s = playback_model();
	if (s->live || !s->path[0]) {
		return;
	}
	library_fav_toggle(s->path, s->title, s->artist);
	refresh_heart(s);
}

// The swipe up, following the finger. Unlocked it dismisses past a quarter of
// the screen; locked, the first deliberate swipe only wakes the controls and
// the screensaver falls back into place -- that swipe is spent there.
static void drag_cb(lv_event_t *e) {
	static lv_point_t start;
	static bool tracking;
	static bool engaged;

	lv_indev_t *indev = lv_indev_active();
	if (!indev) {
		return;
	}
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_PRESSED) {
		lv_indev_get_point(indev, &start);
		lv_anim_delete(saver, anim_y_cb);
		tracking = true;
		engaged = false;
		return;
	}
	if (!tracking) {
		return;
	}
	lv_point_t point;
	lv_indev_get_point(indev, &point);
	int dy = point.y - start.y;

	if (code == LV_EVENT_PRESSING) {
		if (!engaged) {
			if (dy > -DRAG_ENGAGE_PX) {
				return;
			}
			engaged = true;
		}
		int travel = dy < 0 ? dy : 0;
		lv_obj_set_y(saver, locked ? travel / 3 : travel);
		return;
	}

	if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
		tracking = false;
		if (!engaged) {
			return;
		}
		engaged = false;
		if (locked) {
			if (dy < -screen_h / 6) {
				locked = false;
				refresh_lock();
			}
			slide_to(0);
			return;
		}
		slide_to(dy < -screen_h / 4 ? -screen_h : 0);
	}
}

// ---------------------------------------------------------------------------
// construction
// ---------------------------------------------------------------------------

static lv_obj_t *build_lock_box(lv_obj_t *parent) {
	// On the hint's line, which it replaces while the controls are inert.
	lv_obj_t *box = ui_box(parent);
	lv_obj_set_size(box, screen_w, 40);
	lv_obj_set_pos(box, 0, HINT_Y);
	lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_column(box, 10, 0);
	lv_obj_t *icon = lv_image_create(box);
	lv_image_set_src(icon, &icon_lock);
	lv_obj_add_style(icon, &theme_style_icon, 0);
	ui_label(box, UI_TEXT_SUPPORT, tr("saver_swipe_to_unlock"));
	return box;
}

static void build_queue_sheet(void) {
	ui_sheet_create(saver, &queue_sheet, 620, tr("saver_up_next"));
	for (int i = 0; i < QUEUE_ROWS; i++) {
		queue_rows[i].index = -1;
		ui_row_create(queue_sheet.body, &queue_rows[i].row, &icon_check, queue_row_cb, &queue_rows[i]);
		lv_obj_set_hidden(queue_rows[i].row.row, true);
	}
	queue_more = ui_label(queue_sheet.body, UI_TEXT_CAPTION, "");
	lv_obj_set_style_pad_all(queue_more, 16, 0);
	lv_obj_t *manage = ui_button(queue_sheet.footer, &icon_queue_small, tr("saver_manage_queue"), false,
								 manage_queue_cb, NULL);
	lv_obj_set_width(manage, lv_pct(100));
	lv_obj_set_style_margin_top(manage, 8, 0);
}

void screensaver_init(gui_config_t *cfg) {
	screen_w = cfg->screen_width;
	screen_h = cfg->screen_height;

	screensaver_set_card_root(cfg->sd_root_path);
	// On by default: the playback screensaver is how the R1 is meant to be
	// woken -- Power, then the controls are already there.
	enabled = config_get_bool("screen", "screensaver", true);
	touch_lock = config_get_bool("screen", "touch_lock", false);
	source = config_get_int("screen", "screensaver_source", SCREENSAVER_SOURCE_ALBUM) == SCREENSAVER_SOURCE_IMAGES
				 ? SCREENSAVER_SOURCE_IMAGES
				 : SCREENSAVER_SOURCE_ALBUM;

	saver = lv_obj_create(lv_layer_top());
	lv_obj_remove_style_all(saver);
	lv_obj_set_size(saver, screen_w, screen_h);
	lv_obj_set_pos(saver, 0, 0);
	lv_obj_add_style(saver, &theme_style_screen, 0);
	lv_obj_set_scrollable(saver, false);
	lv_obj_set_clickable(saver, true);
	lv_obj_set_hidden(saver, true);
	lv_obj_add_event_cb(saver, drag_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(saver, drag_cb, LV_EVENT_PRESSING, NULL);
	lv_obj_add_event_cb(saver, drag_cb, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(saver, drag_cb, LV_EVENT_PRESS_LOST, NULL);

	backdrop_img = lv_image_create(saver);
	lv_obj_set_pos(backdrop_img, 0, 0);
	lv_obj_set_clickable(backdrop_img, false);
	lv_obj_set_hidden(backdrop_img, true);
	backdrop_dim = ui_box(saver);
	lv_obj_set_size(backdrop_dim, screen_w, screen_h);
	lv_obj_set_style_bg_color(backdrop_dim, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(backdrop_dim, LV_OPA_60, 0);
	lv_obj_set_hidden(backdrop_dim, true);

	// The status line: time and battery, then the date and what is playing.
	status_time = clocklabel_create(saver, &font_ui_18, 18, &font_ui_14, 14);
	lv_obj_add_style(status_time, &theme_style_text, 0);
	lv_obj_set_pos(status_time, UI_MARGIN, 10);
	status_battery = ui_label(saver, UI_TEXT_SUPPORT, "");
	lv_obj_align(status_battery, LV_ALIGN_TOP_RIGHT, -UI_MARGIN, 10);

	date_label = ui_label(saver, UI_TEXT_CAPTION, "");
	lv_obj_set_pos(date_label, UI_MARGIN, 38);
	source_label = ui_label(saver, UI_TEXT_CAPTION, "");
	lv_obj_set_style_text_color(source_label, theme()->accent, 0);
	lv_obj_align(source_label, LV_ALIGN_TOP_RIGHT, -UI_MARGIN, 38);

	playing_group = ui_box(saver);
	lv_obj_set_size(playing_group, screen_w, screen_h);

	ui_cover_create(playing_group, COVER_MAX, 10, &cover);
	lv_obj_set_pos(cover.box, (screen_w - COVER_MAX) / 2, COVER_TOP);

	meta = ui_box(playing_group);
	lv_obj_set_width(meta, screen_w - 2 * UI_MARGIN);
	lv_obj_set_pos(meta, UI_MARGIN, META_BOTTOM - 80);
	title_label = ui_label(meta, UI_TEXT_TITLE, "");
	lv_obj_set_width(title_label, TITLE_W);
	lv_obj_set_pos(title_label, 0, 0);
	artist_label = ui_label(meta, UI_TEXT_BODY, "");
	lv_obj_add_style(artist_label, &theme_style_text_dim, 0);
	lv_obj_set_width(artist_label, TITLE_W);
	lv_label_set_long_mode(artist_label, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_align(artist_label, LV_ALIGN_BOTTOM_LEFT);
	heart_btn = ui_icon_button(meta, &icon_heart_outline, 56, UI_BUTTON_PLAIN, heart_cb, NULL);
	lv_obj_set_align(heart_btn, LV_ALIGN_BOTTOM_RIGHT);
	lv_obj_set_style_translate_x(heart_btn, 12, 0);

	ui_progress_create(playing_group, &progress);
	lv_obj_set_width(progress.box, screen_w - 2 * UI_MARGIN);
	lv_obj_set_pos(progress.box, UI_MARGIN, PROGRESS_Y);

	ui_transport_create(playing_group, &transport);
	lv_obj_set_pos(transport.row, 0, TRANSPORT_Y);
	lv_obj_set_width(transport.row, screen_w);

	queue_chip = ui_chip(saver, &icon_queue_small, tr("saver_queue"), queue_open_cb, NULL);
	lv_obj_align(queue_chip, LV_ALIGN_TOP_MID, 0, CHIP_Y);

	hint = ui_box(saver);
	lv_obj_set_size(hint, screen_w, 40);
	lv_obj_set_pos(hint, 0, HINT_Y);
	lv_obj_set_flex_flow(hint, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(hint, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_t *chev = lv_image_create(hint);
	lv_image_set_src(chev, &icon_swipe_up);
	lv_obj_add_style(chev, &theme_style_icon, 0);
	lv_obj_set_style_image_opa(chev, LV_OPA_60, 0);
	hint_label = ui_label(hint, UI_TEXT_CAPTION, tr("saver_swipe_to_return"));

	lock_box = build_lock_box(saver);
	lv_obj_set_hidden(lock_box, true);

	// Nothing loaded: say so, and give the obvious way out. No fictitious
	// metadata, no skip buttons that cannot do anything.
	empty_box = ui_empty_state(saver, &icon_music_note, tr("saver_nothing_playing"),
							   tr("saver_nothing_playing_body"), tr("saver_open_library"), open_library_cb, NULL);
	lv_obj_set_width(empty_box, screen_w);
	lv_obj_align(empty_box, LV_ALIGN_CENTER, 0, -40);
	lv_obj_set_hidden(empty_box, true);

	build_queue_sheet();

	playback_model_subscribe(model_cb, NULL);

	clock_timer = lv_timer_create(clock_timer_cb, 1000, NULL);
	lv_timer_pause(clock_timer);
	power_pause_in_standby(clock_timer);
}
