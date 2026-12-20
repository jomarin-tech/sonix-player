#include "custom_theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "src/system/core/json.h"
#include "src/system/device/system.h"

static theme_layout_t layout = {.tile_radius = 12, .grid_gap = 14};

const theme_layout_t *theme_layout(void) { return &layout; }

static void read_color(const json_doc_t *doc, int obj, const char *key, lv_color_t *color) {
	char hex[9];
	if (!json_obj_str(doc, obj, key, hex, sizeof(hex))) return;
	if (strlen(hex) == 7 && hex[0] == '#' && strspn(hex + 1, "0123456789abcdefABCDEF") == 6) {
		*color = lv_color_hex(strtoul(hex + 1, NULL, 16));
	}
}

static void palette(const json_doc_t *doc, int obj, theme_palette_t *p) {
	read_color(doc, obj, "screen_bg", &p->screen_bg);
	read_color(doc, obj, "surface", &p->surface);
	read_color(doc, obj, "surface_pressed", &p->surface_pressed);
	read_color(doc, obj, "panel", &p->panel);
	read_color(doc, obj, "cover_bg", &p->cover_bg);
	read_color(doc, obj, "text_primary", &p->text_primary);
	read_color(doc, obj, "text_secondary", &p->text_secondary);
}

// Optional, read once before LVGL constructs the screens. Missing values
// inherit the built-in defaults. The card is never written by this loader.
void custom_theme_load(theme_palette_t *dark, theme_palette_t *light, lv_color_t *accent) {
	const char *path = NULL;
#ifdef HOST_BUILD
	path = getenv("SONIX_THEME");
#endif
	char file[512];
	if (!path) {
		const char *root = storage_sd_root();
		if (!root || !*root) return;
		snprintf(file, sizeof(file), "%s/Themes/Custom/theme.json", root);
		path = file;
	}
	FILE *fp = fopen(path, "rb");
	if (!fp) return;
	char text[4096];
	size_t length = fread(text, 1, sizeof(text), fp);
	bool valid = length < sizeof(text) && !ferror(fp);
	fclose(fp);
	if (!valid) return;
	text[length] = 0;
	json_doc_t doc;
	if (!json_parse(text, &doc)) {
		fprintf(stderr, "theme: invalid JSON in %s\n", path);
		return;
	}
	int root = json_root(&doc);
	palette(&doc, json_get(&doc, root, "dark"), dark);
	palette(&doc, json_get(&doc, root, "light"), light);
	read_color(&doc, root, "accent", accent);
	long radius = json_obj_long(&doc, root, "tile_radius", layout.tile_radius);
	long gap = json_obj_long(&doc, root, "grid_gap", layout.grid_gap);
	if (radius >= 0 && radius <= 48) layout.tile_radius = radius;
	if (gap >= 0 && gap <= 24) layout.grid_gap = gap;
	json_free(&doc);
}
