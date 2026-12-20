#ifndef CUSTOM_THEME_H
#define CUSTOM_THEME_H

#include "theme.h"

typedef struct {
	int tile_radius;
	int grid_gap;
} theme_layout_t;

const theme_layout_t *theme_layout(void);
void custom_theme_load(theme_palette_t *dark, theme_palette_t *light, lv_color_t *accent);

#endif
