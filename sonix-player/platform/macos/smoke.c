#include "smoke.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include "src/gui/library/music.h"
#include "src/gui/nowplaying/player.h"
#include "src/system/library/library.h"
#include "src/system/playback/device_state.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/custom_theme.h"
#include "src/gui/shell/theme.h"
#include "src/gui/settings/settings.h"
#include "src/gui/settings/screensaver.h"
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/audio.h"
#include "src/system/device/power.h"
#include "src/system/device/sysinfo.h"
#include "src/system/device/system.h"
#include "src/system/image/png_write.h"
#include "lvgl/src/misc/lv_timer_private.h"
#include "lvgl/src/display/lv_display_private.h"
#include <math.h>

#include <mach-o/dyld.h>

// Run from an isolated card. Exercise the real SDL and LVGL event loop.
static void check(bool ok, const char *what) {
	if (!ok) {
		fprintf(stderr, "macOS smoke test failed: %s\n", what);
		exit(1);
	}
}

static void click(bool down, int x, int y) {
	SDL_Event event = {0};
	event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
	event.button.windowID = SDL_GetWindowID(lv_sdl_window_get_window(lv_display_get_default()));
	event.button.button = SDL_BUTTON_LEFT;
	event.button.state = down ? SDL_PRESSED : SDL_RELEASED;
	event.button.x = x;
	event.button.y = y;
	check(SDL_PushEvent(&event) == 1, "SDL mouse input");
}

static void key(SDL_Keycode sym) {
	SDL_Event event = {0};
	event.type = SDL_KEYDOWN;
	event.key.keysym.sym = sym;
	check(SDL_PushEvent(&event) == 1, "SDL keyboard input");
}

static void capture(const char *path) {
	int width, height;
	uint16_t *pixels = display_capture_frame(&width, &height);
	check(pixels && width == 480 && height == 800, "R1 frame");
	check(png_write_rgb565(path, pixels, width, height), path);
}

static bool playing(const char *ext) {
	char path[1024];
	audio_get_current_file(path, sizeof(path));
	return audio_get_status() == AUDIO_STATUS_PLAYING && strstr(path, ext);
}

static void smoke_step(lv_timer_t *timer) {
	static int step;
	static int volume;
	double position, duration;
	audio_get_progress(&position, &duration);
	switch (step++) {
	case 0:
		if (library_scan_running()) {
			step--;
			break;
		}
		check(library_track_count() == 3, "demo library scan");
		check(lv_screen_active() == main_menu_screen, "home");
		capture("home.png");
		click(true, 240, 766); // the dock's Library tab
		break;
	case 1:
		click(false, 240, 766);
		break;
	case 2:
		check(lv_screen_active() == music_screen, "open Music");
		capture("music.png");
		volume = get_volume_percent();
		key(SDLK_u);
		break;
	case 3:
		check(get_volume_percent() > volume, "posted volume change");
		if (strcmp(SDL_GetCurrentAudioDriver(), "disk")) set_volume_percent(0);
		key(SDLK_1);
		break;
	case 4:
		check(lv_screen_active() == main_menu_screen, "home shortcut");
		break;
	case 5:
		key(SDLK_n);
		break;
	case 6:
		check(playing(".flac"), "home play button");
		key(SDLK_3);
		break;
	case 7:
		check(player_sheet_is_open(), "Now Playing shortcut");
		check(playing(".flac") && position > 0 && duration == 24, "FLAC playback");
		audio_pause();
		audio_seek(12);
		break;
	case 8:
		check(audio_get_status() == AUDIO_STATUS_PAUSED && position == 12, "paused seek");
		break;
	case 9:
		capture("player.png");
		key(SDLK_5);
		audio_seek(23.75);
		audio_resume();
		break;
	case 10:
		if (!playing(".mp3") || position < 0.05) {
			step--;
			break;
		}
		check(audio_stream_is_lossy() && duration > 23, "automatic advance to MP3");
		key(SDLK_b);
		break;
	case 11:
		if (!playing(".wav") || position < 0.05) {
			step--;
			break;
		}
		check(duration == 24 && audio_get_stream_bits() == 16, "WAV playback");
		key(SDLK_m);
		break;
	case 12:
		if (!playing(".mp3") || position < 0.10) {
			step--;
			break;
		}
		audio_stop();
		check(audio_get_status() == AUDIO_STATUS_STOPPED, "stop");
		key(SDLK_4);
		break;
	default:
		check(lv_screen_active() == settings_screen, "settings shortcut");
		printf("Sonix macOS smoke test passed (%s, %s, FLAC/MP3/WAV, queue, gestures)\n",
			   SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver());
		exit(0);
	}
}

void macos_smoke_start(void) {
	check(strcmp(sysinfo_device_name(), "HiBy R1") == 0, "R1 resources");
	check(storage_sd_writable() && !storage_sd_device(), "virtual SD card");
	check(gui_post_wake_fd() >= 0, "GUI wakeup descriptor");
	check(audio_get_status() == AUDIO_STATUS_PAUSED, "demo starts paused");
	const song_metadata_t *meta = device_state_loaded_metadata(NULL);
	check(strcmp(meta->title, "Afterglow") == 0, "FLAC tags");
	lv_timer_create(smoke_step, 250, NULL);
}

// A scripted walk through the interface for design review: one command per
// line in the file named by SONIX_TOUR, run one per tick.
//   wait MS | key C | hold C MS | tap X Y | drag X1 Y1 X2 Y2 | shot NAME | play | pause | stop
//   touchlock 0|1 | exit
static char **tour_lines;
static int tour_count, tour_index;
static uint32_t tour_resume_at;

static void motion(int x, int y, bool pressed) {
	SDL_Event event = {0};
	event.type = SDL_MOUSEMOTION;
	event.motion.windowID = SDL_GetWindowID(lv_sdl_window_get_window(lv_display_get_default()));
	event.motion.state = pressed ? SDL_BUTTON_LMASK : 0;
	event.motion.x = x;
	event.motion.y = y;
	check(SDL_PushEvent(&event) == 1, "SDL mouse motion");
}

static void key_edge(SDL_Keycode sym, bool down) {
	SDL_Event event = {0};
	event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
	event.key.keysym.sym = sym;
	check(SDL_PushEvent(&event) == 1, "SDL keyboard input");
}

// --- contrast audit -------------------------------------------------------
//
// For "contrast NAME" in a tour: every visible label and recoloured icon on
// every built screen, against the background actually behind it (the nearest
// ancestor that paints a mostly opaque fill). Pairs under 3:1 are printed --
// white text on the lime accent is about 1.3:1.

static double channel_lin(uint8_t v) {
	double c = v / 255.0;
	return c <= 0.03928 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(lv_color_t c) {
	return 0.2126 * channel_lin(c.red) + 0.7152 * channel_lin(c.green) + 0.0722 * channel_lin(c.blue);
}

static double contrast(lv_color_t a, lv_color_t b) {
	double la = luminance(a), lb = luminance(b);
	return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

static bool shown(lv_obj_t *o) {
	for (; o; o = lv_obj_get_parent(o)) {
		if (lv_obj_is_hidden(o) || lv_obj_get_style_opa(o, 0) < LV_OPA_50) return false;
	}
	return true;
}

// The fill behind `o`, and the object that paints it. False when an image or
// nothing at all is behind it, which this cannot judge.
static bool backdrop(lv_obj_t *o, lv_color_t *out, lv_obj_t **painter) {
	for (lv_obj_t *p = o; p; p = lv_obj_get_parent(p)) {
		if (p != o && lv_obj_check_type(p, &lv_image_class)) return false;
		if (lv_obj_get_style_bg_image_src(p, 0)) return false;
		if (lv_obj_get_style_bg_opa(p, 0) >= LV_OPA_70) {
			*out = lv_obj_get_style_bg_color(p, 0);
			*painter = p;
			return true;
		}
	}
	return false;
}

static int contrast_found;

static void contrast_walk(lv_obj_t *o, int screen, const char *name) {
	if (!shown(o)) return;
	lv_color_t fg, bg;
	lv_obj_t *painter = NULL;
	const char *what = NULL;
	char text[64] = "";
	if (lv_obj_check_type(o, &lv_label_class)) {
		const char *t = lv_label_get_text(o);
		if (t && t[0] && lv_obj_get_style_text_opa(o, 0) >= LV_OPA_70) {
			fg = lv_obj_get_style_text_color(o, 0);
			what = "text";
			snprintf(text, sizeof(text), "%s", t);
		}
	} else if (lv_obj_check_type(o, &lv_image_class) && lv_obj_get_style_image_recolor_opa(o, 0) >= LV_OPA_70) {
		fg = lv_obj_get_style_image_recolor(o, 0);
		what = "icon";
	}
	if (what && lv_obj_get_width(o) > 0 && lv_obj_get_height(o) > 0 && backdrop(o, &bg, &painter)) {
		double r = contrast(fg, bg);
		if (r < 3.0) {
			contrast_found++;
			for (char *c = text; *c; c++) if (*c == '\n') *c = ' ';
			lv_area_t at;
			lv_obj_get_coords(o, &at);
			printf("tour: contrast %s screen=%d %s %.2f:1 fg=#%02x%02x%02x bg=#%02x%02x%02x at=%d,%d %dx%d \"%s\"\n",
				   name, screen, what, r, fg.red, fg.green, fg.blue, bg.red, bg.green, bg.blue, (int)at.x1, (int)at.y1,
				   (int)lv_area_get_width(&at), (int)lv_area_get_height(&at), text);
		}
	}
	uint32_t n = lv_obj_get_child_count(o);
	for (uint32_t i = 0; i < n; i++) contrast_walk(lv_obj_get_child(o, (int32_t)i), screen, name);
}

static void contrast_audit(const char *name) {
	lv_display_t *d = lv_display_get_default();
	contrast_found = 0;
	for (uint32_t i = 0; i < d->screen_cnt; i++) contrast_walk(d->screens[i], (int)i, name);
	contrast_walk(lv_layer_top(), -1, name);
	printf("tour: contrast %s done, %d low-contrast item(s)\n", name, contrast_found);
}

static void tour_step(lv_timer_t *timer) {
	(void)timer;
	static int pending_up = -1, up_x, up_y;
	static int drag_left, drag_x, drag_y, drag_dx, drag_dy;
	static SDL_Keycode held_key;
	if (SDL_GetTicks() < tour_resume_at) return;
	if (held_key) {
		key_edge(held_key, false);
		held_key = 0;
		return;
	}
	if (pending_up >= 0) {
		click(false, up_x, up_y);
		pending_up = -1;
		return;
	}
	if (drag_left > 0) {
		drag_x += drag_dx;
		drag_y += drag_dy;
		motion(drag_x, drag_y, true);
		if (--drag_left == 0) {
			click(false, drag_x, drag_y);
		}
		return;
	}
	if (tour_index >= tour_count) {
		printf("tour: finished\n");
		exit(0);
	}
	const char *line = tour_lines[tour_index++];
	int a, b, c, d;
	char word[256];
	if (sscanf(line, "wait %d", &a) == 1) {
		tour_resume_at = SDL_GetTicks() + (uint32_t)a;
	} else if (sscanf(line, "hold %255s %d", word, &a) == 2) {
		held_key = (SDL_Keycode)word[0];
		key_edge(held_key, true);
		tour_resume_at = SDL_GetTicks() + (uint32_t)a;
	} else if (sscanf(line, "key %255s", word) == 1) {
		key_edge((SDL_Keycode)word[0], true);
		held_key = (SDL_Keycode)word[0];
	} else if (sscanf(line, "tap %d %d", &a, &b) == 2) {
		motion(a, b, false);
		click(true, a, b);
		pending_up = 1, up_x = a, up_y = b;
	} else if (sscanf(line, "drag %d %d %d %d", &a, &b, &c, &d) == 4) {
		click(true, a, b);
		drag_left = 8, drag_x = a, drag_y = b, drag_dx = (c - a) / 8, drag_dy = (d - b) / 8;
	} else if (sscanf(line, "shot %255s", word) == 1) {
		capture(word);
		printf("tour: captured %s\n", word);
	} else if (strncmp(line, "play", 4) == 0) {
		audio_resume();
	} else if (strncmp(line, "pause", 5) == 0) {
		audio_pause();
	} else if (sscanf(line, "touchlock %d", &a) == 1) {
		screensaver_set_touch_lock(a != 0);
	} else if (strncmp(line, "stop", 4) == 0) {
		audio_stop();
	} else if (sscanf(line, "timers %255s", word) == 1) {
		// Every LVGL timer that is not paused: its period, how long since it
		// last ran, and its callback as an address in the image, for atos.
		// What the battery audit reads to see what still wakes the loop.
		printf("tour: timers %s base=%p\n", word, (void *)_dyld_get_image_header(0));
		uint32_t now = lv_tick_get();
		for (lv_timer_t *t = lv_timer_get_next(NULL); t; t = lv_timer_get_next(t)) {
			if (t->paused) continue;
			printf("tour: timer %s %p period=%u since=%u\n", word, (void *)t->timer_cb, (unsigned)t->period,
				   (unsigned)(now - t->last_run));
		}
	} else if (sscanf(line, "theme %255s", word) == 1) {
		theme_set_dark(strcmp(word, "light") != 0);
	} else if (sscanf(line, "contrast %255s", word) == 1) {
		contrast_audit(word);
	} else if (sscanf(line, "mkplaylist %255[^\n]", word) == 1) {
		// A folder playlist made while the player runs, the way one copied
		// over USB appears: <card>/Playlists/<name>, linked to the demo album.
		const char *card = getenv("SONIX_SD_ROOT");
		char dir[1024], src[1024], dst[1200];
		snprintf(dir, sizeof(dir), "%s/Playlists", card ? card : ".");
		mkdir(dir, 0755);
		snprintf(dir, sizeof(dir), "%s/Playlists/%s", card ? card : ".", word);
		mkdir(dir, 0755);
		snprintf(src, sizeof(src), "%s/Music/Sonix Demo", card ? card : ".");
		DIR *album = opendir(src);
		struct dirent *de;
		while (album && (de = readdir(album)) != NULL) {
			if (de->d_name[0] == '.') continue;
			char from[1400];
			snprintf(from, sizeof(from), "%s/%s", src, de->d_name);
			snprintf(dst, sizeof(dst), "%s/%s", dir, de->d_name);
			link(from, dst);
		}
		if (album) closedir(album);
		printf("tour: made folder playlist %s\n", dir);
	} else if (strncmp(line, "exit", 4) == 0) {
		exit(0);
	}
}

void macos_tour_start(const char *path) {
	FILE *fp = fopen(path, "r");
	check(fp != NULL, "tour script");
	char line[512];
	while (fgets(line, sizeof(line), fp)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!line[0] || line[0] == '#') continue;
		tour_lines = realloc(tour_lines, sizeof(char *) * (size_t)(tour_count + 1));
		tour_lines[tour_count++] = strdup(line);
	}
	fclose(fp);
	tour_resume_at = SDL_GetTicks() + 1500; // let the library scan settle
	lv_timer_create(tour_step, 60, NULL);
}
