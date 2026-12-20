// Phase 1 display check. Only the SDL, font and rendering paths run here.
#include "lvgl/lvgl.h"
#include "src/gui/fonts/fonts.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

enum { R1_WIDTH = 480, R1_HEIGHT = 800 };

static void label(lv_obj_t *screen, const char *text, const lv_font_t *font, unsigned color, int y) {
	lv_obj_t *obj = lv_label_create(screen);
	lv_label_set_text(obj, text);
	lv_obj_set_style_text_font(obj, font, 0);
	lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
	lv_obj_align(obj, LV_ALIGN_CENTER, 0, y);
}

static void draw_check(void) {
	lv_obj_t *screen = lv_screen_active();
	lv_obj_set_style_bg_color(screen, lv_color_hex(0x10151e), 0);
	const int heights[] = {14, 34, 66, 42, 94, 56, 28, 48, 76, 34, 14};
	for (int i = 0; i < 11; i++) {
		lv_obj_t *bar = lv_obj_create(screen);
		lv_obj_remove_style_all(bar);
		lv_obj_set_size(bar, 9, heights[i]);
		lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
		lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
		lv_obj_set_style_bg_color(bar, lv_color_mix(lv_color_hex(0x86ead5), lv_color_hex(0x699bff), i * 25), 0);
		lv_obj_align(bar, LV_ALIGN_CENTER, (i - 5) * 16, -66);
	}
	label(screen, "Sonix Player", &font_ui_36_bold, 0xffffff, 34);
	label(screen, "HiBy R1  /  480 × 800", &font_ui_20, 0xa6b4ca, 80);
	label(screen, "macOS display test", &font_ui_16, 0x8d9fb9, 340);
}

// Verify that the text actually reached the frame buffer, even on SDL's
// dummy video driver. The title is the only object in this band.
static bool rendered_title(lv_display_t *display) {
	lv_draw_buf_t *buf = lv_display_get_buf_active(display);
	if (!buf || buf->header.w != R1_WIDTH || buf->header.h != R1_HEIGHT) {
		return false;
	}
	int bytes = lv_color_format_get_size(lv_display_get_color_format(display));
	const void *background = lv_draw_buf_goto_xy(buf, 0, 0);
	for (int y = 420; y < 450; y++) {
		for (int x = 100; x < 380; x++) {
			if (memcmp(background, lv_draw_buf_goto_xy(buf, x, y), bytes) != 0) {
				return true;
			}
		}
	}
	return false;
}

int main(int argc, char **argv) {
	bool smoke = argc == 2 && strcmp(argv[1], "--smoke") == 0;
	lv_init();
	if (!fonts_init()) {
		return 1;
	}
	lv_display_t *display = lv_sdl_window_create(R1_WIDTH, R1_HEIGHT);
	if (!display) {
		fprintf(stderr, "SDL window creation failed: %s\n", SDL_GetError());
		return 1;
	}
	lv_sdl_window_set_title(display, "Sonix Player • HiBy R1 display test");
	lv_sdl_window_set_resizeable(display, false);
	draw_check();
	lv_refr_now(display);
	if (!rendered_title(display)) {
		fprintf(stderr, "Missing title or unexpected display dimensions\n");
		return 1;
	}
	printf("HiBy R1 display OK: %dx%d, LVGL %d.%d.%d, SDL %s\n", R1_WIDTH, R1_HEIGHT,
		   lv_version_major(), lv_version_minor(), lv_version_patch(), SDL_GetCurrentVideoDriver());

	while (!smoke && lv_display_get_default()) {
		uint32_t delay = lv_timer_handler();
		SDL_Delay(delay > 16 ? 16 : delay);
	}
	if (smoke) {
		lv_display_delete(display);
	}
	lv_sdl_quit();
	// As in main.c, the shared FreeType font chains live until process exit.
	return 0;
}
