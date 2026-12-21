#include "theme.h"
#include "custom_theme.h"

#include "src/system/device/bootlogo.h"
#include "src/system/core/config.h"

#include <stdio.h>
#include <stdlib.h>

lv_style_t theme_style_screen;
lv_style_t theme_style_panel;
lv_style_t theme_style_card;
lv_style_t theme_style_card_pressed;
lv_style_t theme_style_text;
lv_style_t theme_style_text_dim;
lv_style_t theme_style_icon;
lv_style_t theme_style_switch;		   // switch track, off state
lv_style_t theme_style_switch_checked; // switch indicator, on state
lv_style_t theme_style_accent_bg;	   // anything that must follow the accent
lv_style_t theme_style_slider_track;   // a slider's unfilled part
lv_style_t theme_style_on_accent;
lv_style_t theme_style_accent_ink;
lv_style_t theme_style_elevated;
lv_style_t theme_style_divider;
lv_style_t theme_style_text_quiet;

// Sonix R1 design tokens, dark variant: a charcoal canvas, raised surfaces a
// step lighter, warm off-white text and a lime accent. Text and transport
// colours never come from artwork.
static theme_palette_t palette_dark = {
	.screen_bg = LV_COLOR_MAKE(0x10, 0x11, 0x13),
	.surface = LV_COLOR_MAKE(0x1B, 0x1D, 0x21),
	.surface_pressed = LV_COLOR_MAKE(0x2E, 0x31, 0x38),
	.panel = LV_COLOR_MAKE(0x10, 0x11, 0x13),
	.cover_bg = LV_COLOR_MAKE(0x27, 0x2A, 0x30),
	.text_primary = LV_COLOR_MAKE(0xF5, 0xF2, 0xED),
	.text_secondary = LV_COLOR_MAKE(0xAD, 0xB0, 0xB8),
	.accent = LV_COLOR_MAKE(0xD9, 0xE8, 0x8F),
	.on_accent = LV_COLOR_MAKE(0x10, 0x11, 0x13),
	.elevated = LV_COLOR_MAKE(0x27, 0x2A, 0x30),
	.divider = LV_COLOR_MAKE(0x35, 0x38, 0x3E),
	.quiet = LV_COLOR_MAKE(0x83, 0x89, 0x92),
	.dark = true,
};

// Light variant: warm paper, white surfaces, ink text, dark olive accent.
static theme_palette_t palette_light = {
	.screen_bg = LV_COLOR_MAKE(0xF1, 0xF0, 0xE9),
	.surface = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
	.surface_pressed = LV_COLOR_MAKE(0xE2, 0xE1, 0xD8),
	.panel = LV_COLOR_MAKE(0xF1, 0xF0, 0xE9),
	.cover_bg = LV_COLOR_MAKE(0xE2, 0xE1, 0xD8),
	.text_primary = LV_COLOR_MAKE(0x1C, 0x24, 0x24),
	.text_secondary = LV_COLOR_MAKE(0x5F, 0x6C, 0x69),
	.accent = LV_COLOR_MAKE(0x43, 0x53, 0x29),
	.on_accent = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
	.elevated = LV_COLOR_MAKE(0xFF, 0xFF, 0xFF),
	.divider = LV_COLOR_MAKE(0xD9, 0xD8, 0xCF),
	.quiet = LV_COLOR_MAKE(0x7A, 0x84, 0x82),
	.dark = false,
};

// Slot 0's accent per palette: lime reads on charcoal but vanishes on paper.
#define SONIX_ACCENT_DARK lv_color_hex(0xD9E88F)
#define SONIX_ACCENT_LIGHT lv_color_hex(0x435329)

// Whether the dark preset is the chosen one, kept apart from `active` because
// with the dynamic tint on `active` points at a derived copy rather than at
// either preset.
static bool dark_selected = true;

// The dynamic tint: the neutral colours -- backgrounds, cards, the status bar
// -- borrow the accent's hue, the way Material You colours a system from one
// seed. Off by default, remembered in the config.
static bool dynamic_tint;

// The tinted copy of whichever preset is chosen. Rebuilt on every theme,
// accent or tint change; `active` points here while the tint is on.
static theme_palette_t tinted;

static theme_palette_t *active = &palette_dark;

// The accent presets, Adwaita's named accents, ordered as requested: blue
// (the default), then warm to cool -- orange, yellow, green, purple, pink.
static lv_color_t ACCENT_COLORS[THEME_ACCENT_COUNT] = {
	LV_COLOR_MAKE(0xD9, 0xE8, 0x8F), // Sonix lime (the default; olive on light)
	LV_COLOR_MAKE(255, 120, 0),  // orange (#ff7800)
	LV_COLOR_MAKE(229, 165, 10), // yellow (#e5a50a)
	LV_COLOR_MAKE(46, 194, 126), // green (#2ec27e)
	LV_COLOR_MAKE(145, 65, 172), // purple (#9141ac)
	LV_COLOR_MAKE(213, 97, 153), // pink (#d56199)
};
static int accent_index;

lv_color_t theme_accent_preset(int index) {
	if (index < 0 || index >= THEME_ACCENT_COUNT) {
		index = 0;
	}
	return ACCENT_COLORS[index];
}

int theme_get_accent(void) { return accent_index; }

// Black or white, whichever reads on `c`.
static lv_color_t ink_for(lv_color_t c) {
	uint32_t luma = (uint32_t)c.red * 299 + (uint32_t)c.green * 587 + (uint32_t)c.blue * 114;
	return luma > 140000 ? lv_color_make(0x10, 0x11, 0x13) : lv_color_white();
}

// Gives both palettes the accent for `index`. Slot 0 differs per palette.
static void set_palette_accents(int index) {
	if (index == 0) {
		palette_dark.accent = ACCENT_COLORS[0];
		// A theme file may override slot 0; only the built-in lime swaps to olive.
		palette_light.accent = lv_color_eq(ACCENT_COLORS[0], SONIX_ACCENT_DARK) ? SONIX_ACCENT_LIGHT
																			   : ACCENT_COLORS[0];
	} else {
		palette_dark.accent = ACCENT_COLORS[index];
		palette_light.accent = ACCENT_COLORS[index];
	}
	palette_dark.on_accent = ink_for(palette_dark.accent);
	palette_light.on_accent = ink_for(palette_light.accent);
}

// Callers asking to be called back after a theme or accent change. The list
// grows on demand and has no fixed limit: a dropped registration shows up only
// as a page that keeps the colours it was built with, which is invisible until
// somebody changes the accent. A failed allocation is logged for the same
// reason.
static theme_refresh_cb_t *refresh_cbs;
static int refresh_cb_count;
static int refresh_cb_capacity;

// How much of the accent's own saturation a neutral borrows. Dark surfaces
// take more before the hue stops reading as a shade and starts reading as a
// colour; the light ones are nearly white, where the same amount would turn
// the page pastel.
#define TINT_STRENGTH_DARK 0.30f
#define TINT_STRENGTH_LIGHT 0.15f

// Gives a neutral the accent's hue while keeping exactly how light it is: the
// brightest channel of the result is the brightest channel of the input. The
// colour is never pulled towards the accent's own brightness, which is what
// would turn a dark background light under a pale accent; the two channels
// below the brightest do come down, so a tinted surface is fractionally darker
// than the plain one, and that is what the two strengths above are set from.
static lv_color_t tint_with(lv_color_t c, lv_color_t accent, float strength) {
	uint8_t amax = accent.red > accent.green ? accent.red : accent.green;
	if (accent.blue > amax) {
		amax = accent.blue;
	}
	uint8_t amin = accent.red < accent.green ? accent.red : accent.green;
	if (accent.blue < amin) {
		amin = accent.blue;
	}
	uint8_t cmax = c.red > c.green ? c.red : c.green;
	if (c.blue > cmax) {
		cmax = c.blue;
	}
	if (amax == amin || cmax == 0) {
		return c; // a grey accent has no hue to lend, and black takes none
	}

	// The accent's shape: 1 on its brightest channel, 0 on its darkest. Applied
	// to the neutral's own brightness it reproduces that hue at the neutral's
	// level, at a fraction of the accent's saturation.
	float span = (float)(amax - amin);
	float sat = span / (float)amax * strength;
	float shape[3] = {
		((float)accent.red - (float)amin) / span,
		((float)accent.green - (float)amin) / span,
		((float)accent.blue - (float)amin) / span,
	};

	uint8_t out[3];
	for (int i = 0; i < 3; i++) {
		out[i] = (uint8_t)((float)cmax * (1.0f - sat * (1.0f - shape[i])) + 0.5f);
	}
	return lv_color_make(out[0], out[1], out[2]);
}

// Points `active` at the chosen preset, or at a tinted copy of it.
static void rebuild_active(void) {
	theme_palette_t *base = dark_selected ? &palette_dark : &palette_light;

	if (!dynamic_tint) {
		active = base;
		return;
	}

	float strength = base->dark ? TINT_STRENGTH_DARK : TINT_STRENGTH_LIGHT;
	tinted = *base;
	tinted.screen_bg = tint_with(base->screen_bg, base->accent, strength);
	tinted.surface = tint_with(base->surface, base->accent, strength);
	tinted.surface_pressed = tint_with(base->surface_pressed, base->accent, strength);
	tinted.panel = tint_with(base->panel, base->accent, strength);
	tinted.cover_bg = tint_with(base->cover_bg, base->accent, strength);
	tinted.elevated = tint_with(base->elevated, base->accent, strength);
	tinted.divider = tint_with(base->divider, base->accent, strength);
	// Text keeps the plain colours: the monochrome icons are recoloured with
	// text_primary, and they are meant to come through the tint untouched.
	active = &tinted;
}

// Pushes the active palette into the shared styles.
static void apply_palette(void) {
	lv_style_set_bg_color(&theme_style_screen, active->screen_bg);

	lv_style_set_bg_color(&theme_style_panel, active->panel);

	lv_style_set_bg_color(&theme_style_card, active->surface);
	lv_style_set_text_color(&theme_style_card, active->text_primary);

	lv_style_set_bg_color(&theme_style_card_pressed, active->surface_pressed);

	lv_style_set_text_color(&theme_style_text, active->text_primary);
	lv_style_set_text_color(&theme_style_text_dim, active->text_secondary);

	lv_style_set_image_recolor(&theme_style_icon, active->text_primary);

	lv_style_set_bg_color(&theme_style_switch, active->surface_pressed);
	lv_style_set_bg_color(&theme_style_switch_checked, active->accent);

	lv_style_set_bg_color(&theme_style_accent_bg, active->accent);
	lv_style_set_bg_color(&theme_style_slider_track, active->text_secondary);

	lv_style_set_text_color(&theme_style_accent_ink, active->accent);
	lv_style_set_image_recolor(&theme_style_accent_ink, active->accent);
	lv_style_set_text_color(&theme_style_on_accent, active->on_accent);
	lv_style_set_image_recolor(&theme_style_on_accent, active->on_accent);
	lv_style_set_bg_color(&theme_style_elevated, active->elevated);
	lv_style_set_text_color(&theme_style_elevated, active->text_primary);
	lv_style_set_bg_color(&theme_style_divider, active->divider);
	lv_style_set_border_color(&theme_style_divider, active->divider);
	lv_style_set_text_color(&theme_style_text_quiet, active->quiet);
}

void theme_init(void) {
	custom_theme_load(&palette_dark, &palette_light, &ACCENT_COLORS[0]);
	lv_style_init(&theme_style_screen);
	lv_style_set_bg_opa(&theme_style_screen, LV_OPA_COVER);

	lv_style_init(&theme_style_panel);
	lv_style_set_bg_opa(&theme_style_panel, LV_OPA_COVER);

	lv_style_init(&theme_style_card);
	lv_style_set_bg_opa(&theme_style_card, LV_OPA_COVER);

	lv_style_init(&theme_style_card_pressed);
	lv_style_set_bg_opa(&theme_style_card_pressed, LV_OPA_COVER);
	// The default theme grows a pressed button by a few pixels; on a list of
	// cards that reads as the row jumping out of the list, so pin it flat.
	lv_style_set_transform_width(&theme_style_card_pressed, 0);
	lv_style_set_transform_height(&theme_style_card_pressed, 0);

	lv_style_init(&theme_style_text);
	lv_style_init(&theme_style_text_dim);

	lv_style_init(&theme_style_icon);
	lv_style_set_image_recolor_opa(&theme_style_icon, LV_OPA_COVER);

	lv_style_init(&theme_style_switch);
	lv_style_set_bg_opa(&theme_style_switch, LV_OPA_COVER);
	lv_style_init(&theme_style_switch_checked);
	lv_style_set_bg_opa(&theme_style_switch_checked, LV_OPA_COVER);

	lv_style_init(&theme_style_accent_bg);
	lv_style_set_bg_opa(&theme_style_accent_bg, LV_OPA_COVER);
	lv_style_init(&theme_style_slider_track);
	lv_style_set_bg_opa(&theme_style_slider_track, LV_OPA_40);
	lv_style_set_radius(&theme_style_slider_track, LV_RADIUS_CIRCLE);
	lv_style_init(&theme_style_accent_ink);
	lv_style_set_image_recolor_opa(&theme_style_accent_ink, LV_OPA_COVER);
	lv_style_init(&theme_style_on_accent);
	lv_style_set_image_recolor_opa(&theme_style_on_accent, LV_OPA_COVER);
	lv_style_init(&theme_style_elevated);
	lv_style_set_bg_opa(&theme_style_elevated, LV_OPA_COVER);
	lv_style_init(&theme_style_divider);
	lv_style_set_bg_opa(&theme_style_divider, LV_OPA_COVER);
	lv_style_init(&theme_style_text_quiet);

	// Whatever was chosen last time. Dark is the default for a first boot.
	dark_selected = config_get_bool("ui", "dark_theme", true);

	// The accent as it was left; both palettes carry the same one.
	accent_index = (int)config_get_int("ui", "accent", 0);
	if (accent_index < 0 || accent_index >= THEME_ACCENT_COUNT) {
		accent_index = 0;
	}
	set_palette_accents(accent_index);

	dynamic_tint = config_get_bool("ui", "dynamic_tint", false);

	rebuild_active();
	apply_palette();

	// The marker on the flash may be missing or older than these settings.
	bootlogo_follow(active->dark, accent_index);
}

void theme_apply_slider_knob(lv_obj_t *slider) {
	if (!slider) {
		return;
	}
	bool dark = theme()->dark;
	lv_obj_set_style_border_color(slider, dark ? lv_color_black() : lv_color_make(120, 120, 120), LV_PART_KNOB);
	lv_obj_set_style_border_opa(slider, dark ? LV_OPA_10 : LV_OPA_COVER, LV_PART_KNOB);
	lv_obj_set_style_border_width(slider, dark ? 1 : 2, LV_PART_KNOB);
}

void theme_register_refresh(theme_refresh_cb_t cb) {
	if (!cb) {
		return;
	}

	if (refresh_cb_count == refresh_cb_capacity) {
		int wanted = refresh_cb_capacity ? refresh_cb_capacity * 2 : 16;
		theme_refresh_cb_t *grown = realloc(refresh_cbs, (size_t)wanted * sizeof(*grown));
		if (!grown) {
			// A device that cannot find a few dozen bytes has bigger problems,
			// but a registration must never be lost unnoticed.
			fprintf(stderr, "theme: out of memory for refresh callback number %d\n",
					refresh_cb_count + 1);
			return;
		}
		refresh_cbs = grown;
		refresh_cb_capacity = wanted;
	}

	refresh_cbs[refresh_cb_count++] = cb;
}

const theme_palette_t *theme(void) { return active; }

// --- ink on a fill ---------------------------------------------------------

static double ink_channel(uint8_t v) {
	double c = v / 255.0;
	return c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) * ((c + 0.055) / 1.055) * (1.0 + 0.4 * (c - 0.5));
}

// Relative luminance, close enough to WCAG's for choosing between two inks.
static double ink_luminance(lv_color_t c) {
	return 0.2126 * ink_channel(c.red) + 0.7152 * ink_channel(c.green) + 0.0722 * ink_channel(c.blue);
}

static double ink_contrast(lv_color_t a, lv_color_t b) {
	double la = ink_luminance(a), lb = ink_luminance(b);
	return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

lv_color_t theme_ink_on(lv_color_t bg) {
	return ink_contrast(active->on_accent, bg) > ink_contrast(active->text_primary, bg) ? active->on_accent
																						  : active->text_primary;
}

static void ink_child_created_cb(lv_event_t *e);

// Whether this file inked `obj`: those carry its child-created handler, and
// only those lose the ink again.
static bool inked(lv_obj_t *obj) {
	uint32_t n = lv_obj_get_event_count(obj);
	for (uint32_t i = 0; i < n; i++) {
		if (lv_event_dsc_get_cb(lv_obj_get_event_dsc(obj, i)) == ink_child_created_cb) {
			return true;
		}
	}
	return false;
}

// Whether `obj` carries, as its own `prop`, one of the inks this file draws
// with -- either palette's, since the palette may have changed since.
static bool is_ink(lv_obj_t *obj, lv_style_prop_t prop) {
	lv_style_value_t v;
	if (lv_obj_get_local_style_prop(obj, prop, &v, 0) != LV_STYLE_RES_FOUND) {
		return false;
	}
	return lv_color_eq(v.color, palette_dark.on_accent) || lv_color_eq(v.color, palette_light.on_accent);
}

// Inks (or, with `apply` false, un-inks) `obj` and what is inside it. The ink
// is set locally, which outranks the text and icon styles the pages add. An
// image only takes the colour when it is recoloured at all, so setting it on
// artwork is harmless.
static void ink_tree(lv_obj_t *obj, bool apply, lv_color_t ink, bool root) {
	if (!root && lv_obj_get_style_bg_opa(obj, 0) >= LV_OPA_70) {
		return; // paints its own fill: what is inside reads against that
	}
	bool icon = lv_obj_check_type(obj, &lv_image_class);
	if (apply) {
		lv_obj_set_style_text_color(obj, ink, 0);
		if (icon) {
			lv_obj_set_style_image_recolor(obj, ink, 0);
		}
		if (!inked(obj)) {
			lv_obj_add_event_cb(obj, ink_child_created_cb, LV_EVENT_CHILD_CREATED, NULL);
		}
	} else if (inked(obj)) {
		// Only the ink this file put there comes off: a colour the page set
		// itself since -- the plain text colour of a pill that is no longer
		// chosen -- is the page's, and stays.
		if (is_ink(obj, LV_STYLE_TEXT_COLOR)) {
			lv_obj_remove_local_style_prop(obj, LV_STYLE_TEXT_COLOR, 0);
		}
		if (icon && is_ink(obj, LV_STYLE_IMAGE_RECOLOR)) {
			lv_obj_remove_local_style_prop(obj, LV_STYLE_IMAGE_RECOLOR, 0);
		}
		lv_obj_remove_event_cb(obj, ink_child_created_cb);
	}
	uint32_t n = lv_obj_get_child_count(obj);
	for (uint32_t i = 0; i < n; i++) {
		ink_tree(lv_obj_get_child(obj, (int32_t)i), apply, ink, false);
	}
}

// A label or icon added to an inked object after the fact -- a button whose
// caption is made after its fill -- takes the same ink.
static void ink_child_created_cb(lv_event_t *e) {
	lv_obj_t *parent = lv_event_get_current_target(e);
	lv_obj_t *child = lv_event_get_param(e);
	if (child && lv_obj_get_parent(child) == parent) {
		ink_tree(child, true, lv_obj_get_style_text_color(parent, 0), false);
	}
}

// The objects a fill was set on, so their ink can follow a palette change: a
// fill drawn from theme_style_accent_bg changes colour by itself, and the ink
// has to change with it.
static lv_obj_t **ink_roots;
static int ink_root_count;
static int ink_root_capacity;

static void ink_root_deleted_cb(lv_event_t *e) {
	lv_obj_t *obj = lv_event_get_current_target(e);
	for (int i = 0; i < ink_root_count; i++) {
		if (ink_roots[i] == obj) {
			ink_roots[i] = ink_roots[--ink_root_count];
			return;
		}
	}
}

static void ink_root_remember(lv_obj_t *obj) {
	for (int i = 0; i < ink_root_count; i++) {
		if (ink_roots[i] == obj) {
			return;
		}
	}
	if (ink_root_count == ink_root_capacity) {
		int wanted = ink_root_capacity ? ink_root_capacity * 2 : 64;
		lv_obj_t **grown = realloc(ink_roots, (size_t)wanted * sizeof(*grown));
		if (!grown) {
			return; // the ink stays as set; it only misses a later palette change
		}
		ink_roots = grown;
		ink_root_capacity = wanted;
	}
	ink_roots[ink_root_count++] = obj;
	lv_obj_add_event_cb(obj, ink_root_deleted_cb, LV_EVENT_DELETE, NULL);
}

// Inks `obj` for its fill colour: dark ink on a light fill the theme's text
// does not read on, none otherwise. When the fill is first set the opacity is
// not looked at -- pages set it after the colour as often as before -- but a
// palette change finds every page finished, and there a fill that is not
// painted (an idle tab keeps the accent as its colour, at no opacity) inks
// nothing.
static void ink_for_fill(lv_obj_t *obj, bool check_opa) {
	lv_color_t bg = lv_obj_get_style_bg_color(obj, 0);
	bool painted = !check_opa || lv_obj_get_style_bg_opa(obj, 0) >= LV_OPA_70;
	bool needs_ink = painted && ink_contrast(active->text_primary, bg) < 3.0;
	ink_tree(obj, needs_ink, theme_ink_on(bg), true);
}

void theme_fill(lv_obj_t *obj, lv_color_t bg) {
	if (!obj) {
		return;
	}
	lv_obj_set_style_bg_color(obj, bg, 0);
	ink_root_remember(obj);
	ink_for_fill(obj, false);
}

void theme_ink_fill(lv_obj_t *obj, bool on_fill) {
	if (!obj) {
		return;
	}
	if (on_fill) {
		ink_root_remember(obj);
		ink_for_fill(obj, false);
	} else {
		ink_tree(obj, false, active->text_primary, true);
	}
}

// After a palette change: every remembered fill is inked again for the colour
// it paints now.
static void ink_refresh_all(void) {
	for (int i = 0; i < ink_root_count; i++) {
		ink_for_fill(ink_roots[i], true);
	}
}

bool theme_is_dark(void) { return active->dark; }

void theme_set_dark(bool dark) {
	if (active->dark == dark) {
		return;
	}
	theme_toggle();
}

// Which palette the pages on screen were last walked for.
//
// lv_obj_report_style_change(NULL) walks every object of every screen and
// refreshes each one against its whole subtree. The pages here are built at
// startup and stay built, so that is the entire interface -- thousands of
// objects -- for a change that moves nothing but colours, and it takes far
// longer than a frame: the finger is still on the switch when it starts.
//
// A colour is read out of the style at draw time, so the page in front of the
// user is the only one that has to be walked at the moment of the change. The
// pages behind it are walked the first time they are shown again, which is
// where a redraw was going to happen anyway.
static unsigned palette_generation = 1;

static struct screen_generation {
	lv_obj_t *screen;
	unsigned generation;
} *screen_gens;
static int screen_gen_count;
static int screen_gen_capacity;

// True when `screen` still carries an older palette than the one in force, and
// records it as walked for this one. A screen this has never seen is taken as
// current: it was built from the styles as they stand.
//
// An allocation that fails costs a walk per page change rather than a page
// with the wrong colours, which is why the failure is silent here.
static bool screen_is_stale(lv_obj_t *screen) {
	for (int i = 0; i < screen_gen_count; i++) {
		if (screen_gens[i].screen != screen) {
			continue;
		}
		if (screen_gens[i].generation == palette_generation) {
			return false;
		}
		screen_gens[i].generation = palette_generation;
		return true;
	}

	if (screen_gen_count == screen_gen_capacity) {
		int wanted = screen_gen_capacity ? screen_gen_capacity * 2 : 32;
		struct screen_generation *grown = realloc(screen_gens, (size_t)wanted * sizeof(*grown));
		if (!grown) {
			return true;
		}
		screen_gens = grown;
		screen_gen_capacity = wanted;
	}

	screen_gens[screen_gen_count].screen = screen;
	screen_gens[screen_gen_count].generation = palette_generation;
	screen_gen_count++;
	return false;
}

// One tree, refreshed against the styles it carries. LV_STYLE_PROP_ANY takes
// the object's own properties and recurses into its children.
static void refresh_tree(lv_obj_t *obj) {
	if (obj) {
		lv_obj_refresh_style(obj, LV_PART_ANY, LV_STYLE_PROP_ANY);
	}
}

void theme_notify_screen_shown(lv_obj_t *screen) {
	if (screen && screen_is_stale(screen)) {
		refresh_tree(screen);
	}
}

// Repaints after a palette change: the page on screen and the three layers the
// status bar, the player sheet and the popups live on, then the callbacks,
// which catch what cannot be expressed as a shared style -- an icon recoloured
// at runtime, the blurred artwork behind the controls. Those run for every
// page, on screen or not, and cost about as much as one frame in total.
static void refresh_all(void) {
	palette_generation++;

	lv_obj_t *screen = lv_screen_active();
	screen_is_stale(screen);
	refresh_tree(screen);
	refresh_tree(lv_layer_top());
	refresh_tree(lv_layer_sys());
	refresh_tree(lv_layer_bottom());

	for (int i = 0; i < refresh_cb_count; i++) {
		refresh_cbs[i]();
	}
	ink_refresh_all();
}

void theme_toggle(void) {
	dark_selected = !dark_selected;
	rebuild_active();
	apply_palette();

	config_set_bool("ui", "dark_theme", active->dark);
	config_save();

	// The boot logo follows the theme and the accent; see bootlogo.h.
	bootlogo_follow(active->dark, accent_index);

	refresh_all();
}

void theme_set_accent(int index) {
	if (index < 0 || index >= THEME_ACCENT_COUNT) {
		index = 0;
	}
	accent_index = index;
	set_palette_accents(index);
	rebuild_active(); // the tint is drawn from the accent, so it moves with it
	apply_palette();

	config_set_int("ui", "accent", index);
	config_save();

	bootlogo_follow(active->dark, accent_index);

	refresh_all();
}

bool theme_dynamic_tint(void) { return dynamic_tint; }

void theme_set_dynamic_tint(bool on) {
	if (dynamic_tint == on) {
		return;
	}
	dynamic_tint = on;
	rebuild_active();
	apply_palette();

	config_set_bool("ui", "dynamic_tint", on);
	config_save();

	refresh_all();
}
