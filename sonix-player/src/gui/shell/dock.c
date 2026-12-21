#include "dock.h"

#include <stdio.h>
#include <string.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/library/music.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/settings/screensaver.h"
#include "src/gui/settings/settings.h"
#include "src/gui/shell/components.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/playback_model.h"
#include "src/gui/shell/switcher.h"
#include "src/gui/shell/theme.h"
#include "src/gui/shell/keyboard.h"
#include "src/system/core/lang.h"

#define MAX_ALLOWED 48
#define MAX_RESERVED 48
#define MINI_CARD_H 64
#define MINI_GAP 8

static lv_obj_t *dock;
static lv_obj_t *mini;
static lv_obj_t *mini_title;
static lv_obj_t *mini_artist;
static lv_obj_t *mini_play;
static lv_obj_t *mini_next;
static lv_obj_t *mini_bar;
static ui_cover_t mini_cover;
static lv_obj_t *nav;
static lv_obj_t *tab_btn[3];
static lv_obj_t *tab_icon[3];
static lv_obj_t *tab_label[3];

static struct {
	lv_obj_t *screen;
	dock_tab_t tab;
} allowed[MAX_ALLOWED];
static int allowed_count;
static lv_obj_t *reserved[MAX_RESERVED];
static int reserved_count;
static int suppress_count;
static dock_tab_t current_tab = DOCK_TAB_HOME;
static int shown_height = -1;
static int screen_h;

static bool allowed_tab(lv_obj_t *screen, dock_tab_t *tab) {
	for (int i = 0; i < allowed_count; i++) {
		if (allowed[i].screen == screen) {
			if (tab) *tab = allowed[i].tab;
			return true;
		}
	}
	return false;
}

void dock_allow(lv_obj_t *screen, dock_tab_t tab) {
	if (!screen || allowed_tab(screen, NULL) || allowed_count >= MAX_ALLOWED) {
		return;
	}
	allowed[allowed_count].screen = screen;
	allowed[allowed_count].tab = tab;
	allowed_count++;
}

static void apply_reserve(int height) {
	for (int i = 0; i < reserved_count; i++) {
		if (reserved[i]) {
			lv_obj_set_style_pad_bottom(reserved[i], height > 0 ? height + 16 : 16, 0);
		}
	}
}

void dock_reserve(lv_obj_t *scroller) {
	if (!scroller || reserved_count >= MAX_RESERVED) {
		return;
	}
	reserved[reserved_count++] = scroller;
	lv_obj_set_style_pad_bottom(scroller, shown_height > 0 ? shown_height + 16 : 16, 0);
}

int dock_height(void) { return shown_height > 0 ? shown_height : 0; }

static void paint_tabs(void) {
	for (int i = 0; i < 3; i++) {
		bool active = (int)current_tab == i;
		lv_color_t c = active ? theme()->accent : theme()->quiet;
		lv_obj_set_style_image_recolor(tab_icon[i], c, 0);
		lv_obj_set_style_text_color(tab_label[i], c, 0);
	}
}

void dock_sync(void) {
	if (!dock) {
		return;
	}
	lv_obj_t *screen = lv_screen_active();
	dock_tab_t tab;
	bool visible = suppress_count == 0 && allowed_tab(screen, &tab) && !player_sheet_is_open() &&
				   !screensaver_is_visible() && !keyboard_visible_on(screen);
	const playback_snapshot_t *s = playback_model();
	bool with_mini = visible && s->loaded;

	int height = 0;
	if (visible) {
		height = UI_NAV_H + (with_mini ? MINI_CARD_H + MINI_GAP * 2 : 0);
		if (tab != current_tab) {
			current_tab = tab;
			paint_tabs();
		}
	}
	lv_obj_set_hidden(dock, !visible);
	lv_obj_set_hidden(mini, !with_mini);
	if (height != shown_height) {
		shown_height = height;
		if (visible) {
			lv_obj_set_height(dock, height);
			lv_obj_set_y(dock, screen_h - height);
		}
		apply_reserve(height);
	}
	if (visible) {
		lv_obj_move_foreground(dock);
	}
}

void dock_suppress(bool on) {
	suppress_count += on ? 1 : -1;
	if (suppress_count < 0) {
		suppress_count = 0;
	}
	dock_sync();
}

// --- the mini-player ---------------------------------------------------------

static void mini_open_cb(lv_event_t *e) {
	(void)e;
	if (player_sheet_drag_active()) {
		return;
	}
	player_sheet_open(true);
	dock_sync();
}

static void mini_play_cb(lv_event_t *e) {
	(void)e;
	playback_cmd_toggle();
}

static void mini_next_cb(lv_event_t *e) {
	(void)e;
	playback_cmd_next();
}

static void mini_release_cover(void) {
	if (mini_cover.image) {
		ui_cover_set(&mini_cover, NULL);
	}
}

static void model_cb(const playback_snapshot_t *s, unsigned changes, void *user) {
	(void)user;
	if (changes & PLAYBACK_CHANGED_TRACK) {
		lv_label_set_text(mini_title, s->title);
		lv_label_set_text(mini_artist, s->artist);
		dock_sync(); // a track appearing or going away changes the dock's height
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_ART)) {
		ui_cover_set(&mini_cover, s->cover);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_STATE)) {
		ui_icon_button_set_icon(mini_play, s->playing ? &icon_pause_small : &icon_play_small);
	}
	if (changes & (PLAYBACK_CHANGED_TRACK | PLAYBACK_CHANGED_POSITION)) {
		int32_t v = s->duration > 0 ? (int32_t)(s->position * 1000.0 / s->duration) : 0;
		lv_bar_set_value(mini_bar, v < 0 ? 0 : (v > 1000 ? 1000 : v), LV_ANIM_OFF);
	}
	if (changes & PLAYBACK_CHANGED_TRACK) {
		ui_icon_button_set_icon(mini_next, &icon_mini_next);
		ui_set_enabled(mini_next, s->live || s->spoken || s->queue_count > 0);
	}
}

// --- the tabs ----------------------------------------------------------------

static void tab_cb(lv_event_t *e) {
	dock_tab_t tab = (dock_tab_t)(intptr_t)lv_event_get_user_data(e);
	lv_obj_t *root = tab == DOCK_TAB_HOME ? main_menu_screen : (tab == DOCK_TAB_LIBRARY ? music_screen : settings_screen);
	lv_obj_t *active = lv_screen_active();
	if (active == root) {
		// Again on the tab already showing: back to its top.
		lv_obj_t *child = lv_obj_get_child(root, -1);
		for (uint32_t i = 0; i < lv_obj_get_child_count(root); i++) {
			lv_obj_t *c = lv_obj_get_child(root, (int32_t)i);
			if (lv_obj_is_scrollable(c)) {
				lv_obj_scroll_to_y(c, 0, LV_ANIM_ON);
			}
		}
		(void)child;
		return;
	}
	// Each tab starts from its own root: the history under it goes.
	screen_history_reset();
	if (root == main_menu_screen) {
		switch_screen(main_menu_screen);
	} else {
		switch_screen_no_history(root);
	}
	current_tab = tab;
	paint_tabs();
}

static lv_obj_t *build_tab(lv_obj_t *parent, int index, const lv_image_dsc_t *icon, const char *text) {
	lv_obj_t *btn = lv_obj_create(parent);
	lv_obj_remove_style_all(btn);
	lv_obj_set_height(btn, UI_NAV_H);
	lv_obj_set_flex_grow(btn, 1);
	lv_obj_set_clickable(btn, true);
	lv_obj_set_scrollable(btn, false);
	lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_row(btn, 2, 0);
	ui_press_feedback(btn);
	lv_obj_add_event_cb(btn, tab_cb, LV_EVENT_CLICKED, (void *)(intptr_t)index);

	tab_icon[index] = lv_image_create(btn);
	lv_image_set_src(tab_icon[index], icon);
	lv_obj_set_style_image_recolor_opa(tab_icon[index], LV_OPA_COVER, 0);
	lv_obj_set_clickable(tab_icon[index], false);
	tab_label[index] = lv_label_create(btn);
	lv_label_set_text(tab_label[index], text);
	lv_obj_set_style_text_font(tab_label[index], &font_ui_14, 0);
	return btn;
}

static void theme_refresh_cb(void) {
	paint_tabs();
	lv_obj_set_style_bg_color(nav, theme()->panel, 0);
}

void dock_init(gui_config_t *cfg) {
	screen_h = cfg->screen_height;

	dock = lv_obj_create(lv_layer_top());
	lv_obj_remove_style_all(dock);
	lv_obj_set_size(dock, cfg->screen_width, UI_NAV_H);
	lv_obj_set_pos(dock, 0, screen_h - UI_NAV_H);
	lv_obj_set_scrollable(dock, false);
	lv_obj_set_clickable(dock, false);
	lv_obj_set_flex_flow(dock, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(dock, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_hidden(dock, true);

	// The mini-player card. Its own bottom margin and the nav under it.
	mini = lv_obj_create(dock);
	lv_obj_remove_style_all(mini);
	lv_obj_set_size(mini, cfg->screen_width - 2 * 12, MINI_CARD_H);
	lv_obj_set_style_margin_bottom(mini, MINI_GAP, 0);
	lv_obj_add_style(mini, &theme_style_elevated, 0);
	lv_obj_set_style_radius(mini, UI_RADIUS_SMALL, 0);
	lv_obj_set_style_clip_corner(mini, true, 0);
	lv_obj_set_style_pad_left(mini, 8, 0);
	lv_obj_set_style_pad_right(mini, 4, 0);
	lv_obj_set_style_pad_column(mini, 12, 0);
	lv_obj_set_scrollable(mini, false);
	lv_obj_set_clickable(mini, true);
	lv_obj_add_style(mini, &theme_style_card_pressed, LV_STATE_PRESSED);
	lv_obj_set_flex_flow(mini, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(mini, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_add_event_cb(mini, mini_open_cb, LV_EVENT_CLICKED, NULL);
	// Swiping left on it pulls the player in, as from the library pages.
	player_sheet_attach_drag(mini, true);

	ui_cover_create(mini, 48, 8, &mini_cover);

	lv_obj_t *text = ui_box(mini);
	lv_obj_set_flex_grow(text, 1);
	lv_obj_set_height(text, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
	mini_title = ui_label(text, UI_TEXT_BODY, "");
	lv_obj_set_style_text_font(mini_title, &font_ui_20, 0);
	lv_obj_set_width(mini_title, lv_pct(100));
	lv_label_set_long_mode(mini_title, LV_LABEL_LONG_MODE_DOTS);
	ui_label_lines(mini_title, 1);
	mini_artist = ui_label(text, UI_TEXT_SUPPORT, "");
	lv_obj_set_style_text_font(mini_artist, &font_ui_16, 0);
	lv_obj_set_width(mini_artist, lv_pct(100));
	lv_label_set_long_mode(mini_artist, LV_LABEL_LONG_MODE_DOTS);
	ui_label_lines(mini_artist, 1);

	// 56 px targets inside a 64 px card: they consume their own taps, so a
	// press on them never also opens the player.
	mini_play = ui_icon_button(mini, &icon_play_small, 56, UI_BUTTON_PLAIN, mini_play_cb, NULL);
	mini_next = ui_icon_button(mini, &icon_mini_next, 56, UI_BUTTON_PLAIN, mini_next_cb, NULL);

	mini_bar = lv_bar_create(mini);
	lv_obj_set_floating(mini_bar, true);
	lv_obj_set_size(mini_bar, lv_pct(100), 3);
	lv_obj_align(mini_bar, LV_ALIGN_BOTTOM_LEFT, -8, 0);
	lv_obj_set_style_bg_opa(mini_bar, LV_OPA_TRANSP, 0);
	lv_obj_add_style(mini_bar, &theme_style_accent_bg, LV_PART_INDICATOR);
	lv_obj_set_style_radius(mini_bar, 0, 0);
	lv_obj_set_style_radius(mini_bar, 0, LV_PART_INDICATOR);
	lv_bar_set_range(mini_bar, 0, 1000);
	lv_obj_set_clickable(mini_bar, false);

	nav = lv_obj_create(dock);
	lv_obj_remove_style_all(nav);
	lv_obj_set_size(nav, cfg->screen_width, UI_NAV_H);
	lv_obj_set_style_bg_opa(nav, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(nav, theme()->panel, 0);
	lv_obj_set_style_border_side(nav, LV_BORDER_SIDE_TOP, 0);
	lv_obj_set_style_border_width(nav, 1, 0);
	lv_obj_add_style(nav, &theme_style_divider, 0);
	lv_obj_set_style_bg_color(nav, theme()->panel, 0);
	lv_obj_set_scrollable(nav, false);
	lv_obj_set_clickable(nav, true); // taps between tabs stay out of the page
	lv_obj_set_flex_flow(nav, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(nav, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	tab_btn[0] = build_tab(nav, DOCK_TAB_HOME, &icon_nav_home, tr("dock_home"));
	tab_btn[1] = build_tab(nav, DOCK_TAB_LIBRARY, &icon_nav_library, tr("dock_library"));
	tab_btn[2] = build_tab(nav, DOCK_TAB_SETTINGS, &icon_nav_settings, tr("dock_settings"));
	paint_tabs();

	theme_register_refresh(theme_refresh_cb);
	playback_model_on_cover_release(mini_release_cover);
	playback_model_subscribe(model_cb, NULL);
}
