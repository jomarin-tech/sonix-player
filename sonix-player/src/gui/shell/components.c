#include "components.h"

#include <stdio.h>

#include "src/gui/fonts/fonts.h"
#include "src/gui/shell/icons.h"
#include "src/gui/shell/playback_model.h"

static void strip(lv_obj_t *obj) {
	lv_obj_remove_style_all(obj);
	lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
	lv_obj_set_scrollable(obj, false);
}

lv_obj_t *ui_box(lv_obj_t *parent) {
	lv_obj_t *box = lv_obj_create(parent);
	strip(box);
	lv_obj_set_clickable(box, false);
	lv_obj_set_event_bubble(box, true);
	return box;
}

void ui_label_lines(lv_obj_t *label, int lines) {
	if (!label || lines < 1) {
		return;
	}
	const lv_font_t *font = lv_obj_get_style_text_font(label, 0);
	int line = font ? lv_font_get_line_height(font) + lv_obj_get_style_text_line_space(label, 0) : 24;
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_max_height(label, lines * line, 0);
}

lv_obj_t *ui_label(lv_obj_t *parent, ui_text_role_t role, const char *text) {
	lv_obj_t *label = lv_label_create(parent);
	lv_label_set_text(label, text ? text : "");
	switch (role) {
	case UI_TEXT_TITLE:
		lv_obj_set_style_text_font(label, &font_ui_32, 0);
		lv_obj_add_style(label, &theme_style_text, 0);
		break;
	case UI_TEXT_HEADING:
		lv_obj_set_style_text_font(label, &font_ui_28, 0);
		lv_obj_add_style(label, &theme_style_text, 0);
		break;
	case UI_TEXT_BODY:
		lv_obj_set_style_text_font(label, &font_ui_22, 0);
		lv_obj_add_style(label, &theme_style_text, 0);
		break;
	case UI_TEXT_BODY_STRONG:
		lv_obj_set_style_text_font(label, &font_ui_22_bold, 0);
		lv_obj_add_style(label, &theme_style_text, 0);
		break;
	case UI_TEXT_SUPPORT:
		lv_obj_set_style_text_font(label, &font_ui_18, 0);
		lv_obj_add_style(label, &theme_style_text_dim, 0);
		break;
	case UI_TEXT_CAPTION:
		lv_obj_set_style_text_font(label, &font_ui_14, 0);
		lv_obj_add_style(label, &theme_style_text_quiet, 0);
		break;
	}
	return label;
}

// The press: a brief dip in opacity, 80 ms in and out. No growth -- a button
// that jumps under the thumb reads as a layout shift.
void ui_press_feedback(lv_obj_t *obj) {
	static lv_style_transition_dsc_t trans;
	static const lv_style_prop_t props[] = {LV_STYLE_OPA, LV_STYLE_BG_COLOR, 0};
	static lv_style_t pressed;
	static bool ready;
	if (!ready) {
		lv_style_transition_dsc_init(&trans, props, lv_anim_path_linear, UI_MS_PRESS, 0, NULL);
		lv_style_init(&pressed);
		lv_style_set_opa(&pressed, LV_OPA_70);
		lv_style_set_transition(&pressed, &trans);
		ready = true;
	}
	lv_obj_add_style(obj, &pressed, LV_STATE_PRESSED);
}

void ui_set_enabled(lv_obj_t *obj, bool enabled) {
	if (enabled) {
		lv_obj_remove_state(obj, LV_STATE_DISABLED);
		lv_obj_set_style_opa(obj, LV_OPA_COVER, 0);
	} else {
		lv_obj_add_state(obj, LV_STATE_DISABLED);
		lv_obj_set_style_opa(obj, LV_OPA_40, 0);
	}
}

lv_obj_t *ui_icon_button(lv_obj_t *parent, const lv_image_dsc_t *icon, int size, ui_button_kind_t kind,
						 lv_event_cb_t cb, void *user) {
	lv_obj_t *btn = lv_obj_create(parent);
	strip(btn);
	lv_obj_set_size(btn, size, size);
	lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_clickable(btn, true);
	switch (kind) {
	case UI_BUTTON_PLAIN:
		lv_obj_add_style(btn, &theme_style_card_pressed, LV_STATE_PRESSED);
		lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
		break;
	case UI_BUTTON_SURFACE:
		lv_obj_add_style(btn, &theme_style_elevated, 0);
		lv_obj_add_style(btn, &theme_style_card_pressed, LV_STATE_PRESSED);
		break;
	case UI_BUTTON_ACCENT:
		lv_obj_add_style(btn, &theme_style_accent_bg, 0);
		theme_ink_fill(btn, true);
		break;
	}
	ui_press_feedback(btn);

	lv_obj_t *img = lv_image_create(btn);
	lv_image_set_src(img, icon);
	lv_obj_add_style(img, kind == UI_BUTTON_ACCENT ? &theme_style_on_accent : &theme_style_icon, 0);
	lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
	lv_obj_center(img);
	lv_obj_set_clickable(img, false);
	if (cb) {
		lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
	}
	return btn;
}

void ui_icon_button_set_icon(lv_obj_t *button, const lv_image_dsc_t *icon) {
	lv_obj_t *img = lv_obj_get_child(button, 0);
	if (img && lv_image_get_src(img) != icon) {
		lv_image_set_src(img, icon);
	}
}

lv_obj_t *ui_button(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *text, bool accent, lv_event_cb_t cb,
					void *user) {
	lv_obj_t *btn = lv_obj_create(parent);
	strip(btn);
	lv_obj_set_height(btn, UI_BUTTON_H);
	lv_obj_set_style_radius(btn, UI_BUTTON_H / 2, 0);
	lv_obj_set_style_pad_hor(btn, UI_MARGIN, 0);
	lv_obj_set_style_pad_column(btn, 12, 0);
	lv_obj_set_clickable(btn, true);
	lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_add_style(btn, accent ? &theme_style_accent_bg : &theme_style_elevated, 0);
	if (!accent) {
		lv_obj_add_style(btn, &theme_style_card_pressed, LV_STATE_PRESSED);
	}
	ui_press_feedback(btn);
	if (icon) {
		lv_obj_t *img = lv_image_create(btn);
		lv_image_set_src(img, icon);
		lv_obj_add_style(img, accent ? &theme_style_on_accent : &theme_style_icon, 0);
		lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
		lv_obj_set_clickable(img, false);
	}
	lv_obj_t *label = lv_label_create(btn);
	lv_label_set_text(label, text);
	lv_obj_set_style_text_font(label, &font_ui_22, 0);
	lv_obj_add_style(label, accent ? &theme_style_on_accent : &theme_style_text, 0);
	if (cb) {
		lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user);
	}
	return btn;
}

lv_obj_t *ui_chip(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *text, lv_event_cb_t cb, void *user) {
	lv_obj_t *chip = lv_obj_create(parent);
	strip(chip);
	lv_obj_set_size(chip, LV_SIZE_CONTENT, 48);
	lv_obj_set_style_radius(chip, 24, 0);
	lv_obj_set_style_pad_hor(chip, 18, 0);
	lv_obj_set_style_pad_column(chip, 10, 0);
	lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_add_style(chip, &theme_style_elevated, 0);
	lv_obj_add_style(chip, &theme_style_card_pressed, LV_STATE_PRESSED);
	lv_obj_set_clickable(chip, true);
	// A 48 px chip is drawn smaller than it can be hit: pad its target to 60.
	lv_obj_set_ext_click_area(chip, 6);
	ui_press_feedback(chip);
	if (icon) {
		lv_obj_t *img = lv_image_create(chip);
		lv_image_set_src(img, icon);
		lv_obj_add_style(img, &theme_style_icon, 0);
		lv_obj_set_clickable(img, false);
	}
	lv_obj_t *label = lv_label_create(chip);
	lv_label_set_text(label, text ? text : "");
	lv_obj_set_style_text_font(label, &font_ui_18, 0);
	lv_obj_add_style(label, &theme_style_text, 0);
	if (cb) {
		lv_obj_add_event_cb(chip, cb, LV_EVENT_CLICKED, user);
	}
	return chip;
}

void ui_chip_set_text(lv_obj_t *chip, const char *text) {
	lv_obj_t *label = lv_obj_get_child(chip, (int32_t)lv_obj_get_child_count(chip) - 1);
	if (label && lv_obj_check_type(label, &lv_label_class)) {
		lv_label_set_text(label, text);
	}
}

void ui_chip_set_active(lv_obj_t *chip, bool active) {
	uint32_t n = lv_obj_get_child_count(chip);
	if (active) {
		lv_obj_add_style(chip, &theme_style_accent_bg, 0);
		theme_ink_fill(chip, true);
	} else {
		lv_obj_remove_style(chip, &theme_style_accent_bg, 0);
		theme_ink_fill(chip, false);
	}
	for (uint32_t i = 0; i < n; i++) {
		lv_obj_t *child = lv_obj_get_child(chip, (int32_t)i);
		if (active) {
			lv_obj_add_style(child, &theme_style_on_accent, 0);
		} else {
			lv_obj_remove_style(child, &theme_style_on_accent, 0);
		}
	}
}

// --- transport --------------------------------------------------------------

static void prev_cb(lv_event_t *e) {
	(void)e;
	playback_cmd_prev();
}
static void play_cb(lv_event_t *e) {
	(void)e;
	playback_cmd_toggle();
}
static void next_cb(lv_event_t *e) {
	(void)e;
	playback_cmd_next();
}

void ui_transport_create(lv_obj_t *parent, ui_transport_t *out) {
	out->row = ui_box(parent);
	lv_obj_set_size(out->row, lv_pct(100), UI_PLAY_TARGET);
	lv_obj_set_flex_flow(out->row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(out->row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_column(out->row, 28, 0);
	out->prev = ui_icon_button(out->row, &icon_transport_prev, UI_TRANSPORT_TARGET, UI_BUTTON_SURFACE, prev_cb, NULL);
	out->play = ui_icon_button(out->row, &icon_transport_play, UI_PLAY_TARGET, UI_BUTTON_ACCENT, play_cb, NULL);
	out->next = ui_icon_button(out->row, &icon_transport_next, UI_TRANSPORT_TARGET, UI_BUTTON_SURFACE, next_cb, NULL);
}

void ui_transport_set_playing(ui_transport_t *t, bool playing) {
	ui_icon_button_set_icon(t->play, playing ? &icon_transport_pause : &icon_transport_play);
}

static const lv_image_dsc_t *jump_icon(int seconds, bool forward) {
	if (seconds <= 15) return forward ? &icon_next_10 : &icon_prev_10;
	if (seconds <= 45) return forward ? &icon_next_30 : &icon_prev_30;
	return forward ? &icon_next_60 : &icon_prev_60;
}

void ui_transport_set_jumps(ui_transport_t *t, int back_seconds, int forward_seconds) {
	if (back_seconds <= 0 && forward_seconds <= 0) {
		ui_icon_button_set_icon(t->prev, &icon_transport_prev);
		ui_icon_button_set_icon(t->next, &icon_transport_next);
		return;
	}
	ui_icon_button_set_icon(t->prev, jump_icon(back_seconds, false));
	ui_icon_button_set_icon(t->next, jump_icon(forward_seconds, true));
}

void ui_transport_set_skips(ui_transport_t *t, bool enabled) {
	ui_set_enabled(t->prev, enabled);
	ui_set_enabled(t->next, enabled);
}

// --- progress ---------------------------------------------------------------

void ui_progress_create(lv_obj_t *parent, ui_progress_t *out) {
	out->box = ui_box(parent);
	lv_obj_set_size(out->box, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(out->box, LV_FLEX_FLOW_ROW_WRAP);
	lv_obj_set_flex_align(out->box, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
	lv_obj_set_style_pad_row(out->box, 10, 0);

	out->bar = lv_bar_create(out->box);
	lv_obj_set_size(out->bar, lv_pct(100), 6);
	lv_obj_add_style(out->bar, &theme_style_slider_track, 0);
	lv_obj_add_style(out->bar, &theme_style_accent_bg, LV_PART_INDICATOR);
	lv_obj_set_style_radius(out->bar, 3, LV_PART_INDICATOR);
	lv_bar_set_range(out->bar, 0, 1000);
	lv_obj_set_clickable(out->bar, false);

	out->elapsed = ui_label(out->box, UI_TEXT_SUPPORT, "0:00");
	out->total = ui_label(out->box, UI_TEXT_SUPPORT, "0:00");
}

void ui_progress_set(ui_progress_t *p, double position, double duration) {
	int32_t value = duration > 0 ? (int32_t)(position * 1000.0 / duration) : 0;
	if (value > 1000) value = 1000;
	if (value < 0) value = 0;
	lv_bar_set_value(p->bar, value, LV_ANIM_OFF);
	char buf[16];
	playback_format_time(position, buf, sizeof(buf));
	lv_label_set_text(p->elapsed, buf);
	if (duration > 0) {
		playback_format_time(duration, buf, sizeof(buf));
	} else {
		snprintf(buf, sizeof(buf), "--:--");
	}
	lv_label_set_text(p->total, buf);
}

// --- cover ------------------------------------------------------------------

void ui_cover_create(lv_obj_t *parent, int size, int radius, ui_cover_t *out) {
	out->size = size;
	out->box = lv_obj_create(parent);
	strip(out->box);
	lv_obj_set_size(out->box, size, size);
	lv_obj_set_style_radius(out->box, radius, 0);
	lv_obj_set_style_clip_corner(out->box, true, 0);
	lv_obj_set_style_bg_opa(out->box, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(out->box, theme()->cover_bg, 0);
	lv_obj_set_clickable(out->box, false);
	lv_obj_set_event_bubble(out->box, true);

	out->placeholder = lv_image_create(out->box);
	lv_image_set_src(out->placeholder, &icon_music_note);
	lv_obj_add_style(out->placeholder, &theme_style_text_quiet, 0);
	lv_obj_set_style_image_recolor(out->placeholder, theme()->quiet, 0);
	lv_obj_set_style_image_recolor_opa(out->placeholder, LV_OPA_COVER, 0);
	int32_t ph = (int32_t)icon_music_note.header.w;
	if (ph > 0 && size < ph * 2) {
		lv_image_set_scale(out->placeholder, (uint32_t)(256 * size / (ph * 2)));
	}
	lv_obj_center(out->placeholder);

	out->image = lv_image_create(out->box);
	lv_image_set_inner_align(out->image, LV_IMAGE_ALIGN_CENTER);
	lv_obj_set_size(out->image, size, size);
	lv_obj_center(out->image);
	lv_obj_set_hidden(out->image, true);
}

void ui_cover_set(ui_cover_t *c, const lv_image_dsc_t *cover) {
	lv_obj_set_style_bg_color(c->box, theme()->cover_bg, 0);
	if (!cover || cover->header.w == 0 || cover->header.h == 0) {
		lv_image_set_src(c->image, NULL);
		lv_obj_set_hidden(c->image, true);
		lv_obj_set_hidden(c->placeholder, false);
		return;
	}
	lv_image_set_src(c->image, cover);
	int32_t zw = (256 * c->size) / (int32_t)cover->header.w;
	int32_t zh = (256 * c->size) / (int32_t)cover->header.h;
	lv_image_set_scale(c->image, (uint32_t)(zw > zh ? zw : zh));
	lv_obj_set_hidden(c->image, false);
	lv_obj_set_hidden(c->placeholder, true);
}

// --- rows -------------------------------------------------------------------

void ui_row_create(lv_obj_t *parent, ui_row_t *out, const lv_image_dsc_t *trailing_icon, lv_event_cb_t cb,
				   void *user) {
	out->row = lv_obj_create(parent);
	strip(out->row);
	lv_obj_set_size(out->row, lv_pct(100), UI_ROW_H);
	lv_obj_set_style_radius(out->row, UI_RADIUS_SMALL, 0);
	lv_obj_set_style_pad_hor(out->row, 16, 0);
	lv_obj_set_style_pad_column(out->row, 14, 0);
	lv_obj_set_style_bg_color(out->row, theme()->surface, 0);
	lv_obj_set_style_bg_opa(out->row, LV_OPA_TRANSP, 0);
	lv_obj_add_style(out->row, &theme_style_card_pressed, LV_STATE_PRESSED);
	lv_obj_set_clickable(out->row, true);
	lv_obj_set_flex_flow(out->row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(out->row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	lv_obj_t *text = ui_box(out->row);
	lv_obj_set_flex_grow(text, 1);
	lv_obj_set_height(text, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(text, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(text, 2, 0);

	out->title = ui_label(text, UI_TEXT_BODY, "");
	lv_obj_set_width(out->title, lv_pct(100));
	lv_label_set_long_mode(out->title, LV_LABEL_LONG_MODE_DOTS);
	ui_label_lines(out->title, 1);
	out->subtitle = ui_label(text, UI_TEXT_SUPPORT, "");
	lv_obj_set_width(out->subtitle, lv_pct(100));
	lv_label_set_long_mode(out->subtitle, LV_LABEL_LONG_MODE_DOTS);
	ui_label_lines(out->subtitle, 1);

	out->trailing = NULL;
	if (trailing_icon) {
		out->trailing = lv_image_create(out->row);
		lv_image_set_src(out->trailing, trailing_icon);
		lv_obj_add_style(out->trailing, &theme_style_icon, 0);
		lv_obj_set_clickable(out->trailing, false);
	}
	if (cb) {
		lv_obj_add_event_cb(out->row, cb, LV_EVENT_CLICKED, user);
	}
}

void ui_row_set_current(ui_row_t *r, bool current) {
	lv_obj_set_style_bg_color(r->row, theme()->elevated, 0);
	lv_obj_set_style_bg_opa(r->row, current ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
	lv_obj_set_style_text_font(r->title, current ? &font_ui_22_bold : &font_ui_22, 0);
	if (r->trailing) {
		lv_obj_set_style_image_recolor(r->trailing, current ? theme()->accent : theme()->text_secondary, 0);
	}
}

// --- sheet ------------------------------------------------------------------

static void sheet_anim_y(void *obj, int32_t v) { lv_obj_set_y((lv_obj_t *)obj, v); }

static void sheet_closed_cb(lv_anim_t *a) {
	ui_sheet_t *s = lv_anim_get_user_data(a);
	lv_obj_set_hidden(s->scrim, true);
	if (s->on_close) {
		s->on_close();
	}
}

static void sheet_close_cb(lv_event_t *e) { ui_sheet_close(lv_event_get_user_data(e)); }

static void scrim_cb(lv_event_t *e) {
	// A tap on the dimmed area above the sheet closes it; one on the sheet
	// itself lands on the sheet and never gets here.
	if (lv_event_get_target(e) == lv_event_get_current_target(e)) {
		ui_sheet_close(lv_event_get_user_data(e));
	}
}

void ui_sheet_create(lv_obj_t *parent, ui_sheet_t *out, int height, const char *title) {
	int ph = lv_obj_get_height(parent);
	out->on_close = NULL;
	out->scrim = lv_obj_create(parent);
	strip(out->scrim);
	lv_obj_set_size(out->scrim, lv_pct(100), lv_pct(100));
	lv_obj_set_style_bg_color(out->scrim, lv_color_black(), 0);
	lv_obj_set_style_bg_opa(out->scrim, LV_OPA_40, 0);
	lv_obj_set_clickable(out->scrim, true);
	lv_obj_add_event_cb(out->scrim, scrim_cb, LV_EVENT_CLICKED, out);
	lv_obj_set_hidden(out->scrim, true);

	out->sheet = lv_obj_create(out->scrim);
	strip(out->sheet);
	lv_obj_set_size(out->sheet, lv_pct(100), height);
	lv_obj_set_pos(out->sheet, 0, ph - height);
	lv_obj_add_style(out->sheet, &theme_style_card, 0);
	lv_obj_set_style_radius(out->sheet, 28, 0);
	lv_obj_set_style_pad_hor(out->sheet, 16, 0);
	lv_obj_set_style_pad_top(out->sheet, 14, 0);
	lv_obj_set_style_pad_bottom(out->sheet, 40, 0); // the rounded bottom sits off-screen
	lv_obj_set_style_pad_row(out->sheet, 8, 0);
	lv_obj_set_clickable(out->sheet, true);
	lv_obj_set_flex_flow(out->sheet, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_height(out->sheet, height + 28);

	lv_obj_t *handle = lv_obj_create(out->sheet);
	strip(handle);
	lv_obj_set_size(handle, 44, 5);
	lv_obj_set_style_radius(handle, 3, 0);
	lv_obj_add_style(handle, &theme_style_divider, 0);
	lv_obj_set_style_align(handle, LV_ALIGN_TOP_MID, 0);
	lv_obj_set_flex_align(out->sheet, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START);

	lv_obj_t *head = ui_box(out->sheet);
	lv_obj_set_size(head, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_style_pad_hor(head, 8, 0);
	lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_t *titles = ui_box(head);
	lv_obj_set_flex_grow(titles, 1);
	lv_obj_set_height(titles, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(titles, LV_FLEX_FLOW_COLUMN);
	out->title = ui_label(titles, UI_TEXT_HEADING, title);
	out->subtitle = ui_label(titles, UI_TEXT_SUPPORT, "");
	out->close = ui_icon_button(head, &icon_close, 60, UI_BUTTON_PLAIN, sheet_close_cb, out);

	out->body = lv_obj_create(out->sheet);
	strip(out->body);
	lv_obj_set_scrollable(out->body, true);
	lv_obj_set_scroll_dir(out->body, LV_DIR_VER);
	lv_obj_set_width(out->body, lv_pct(100));
	lv_obj_set_flex_grow(out->body, 1);
	lv_obj_set_flex_flow(out->body, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(out->body, 4, 0);

	out->footer = ui_box(out->sheet);
	lv_obj_set_size(out->footer, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(out->footer, LV_FLEX_FLOW_COLUMN);
}

bool ui_sheet_is_open(const ui_sheet_t *s) { return s->scrim && !lv_obj_is_hidden(s->scrim); }

void ui_sheet_open(ui_sheet_t *s) {
	lv_obj_t *parent = lv_obj_get_parent(s->scrim);
	int ph = lv_obj_get_height(parent);
	int h = lv_obj_get_height(s->sheet) - 28;
	lv_obj_set_hidden(s->scrim, false);
	lv_obj_move_foreground(s->scrim);
	lv_anim_delete(s->sheet, sheet_anim_y);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, s->sheet);
	lv_anim_set_exec_cb(&a, sheet_anim_y);
	lv_anim_set_values(&a, ph, ph - h);
	lv_anim_set_duration(&a, UI_MS_SHEET);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_start(&a);
}

void ui_sheet_close(ui_sheet_t *s) {
	if (!ui_sheet_is_open(s)) {
		return;
	}
	lv_obj_t *parent = lv_obj_get_parent(s->scrim);
	int ph = lv_obj_get_height(parent);
	lv_anim_delete(s->sheet, sheet_anim_y);
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, s->sheet);
	lv_anim_set_user_data(&a, s);
	lv_anim_set_exec_cb(&a, sheet_anim_y);
	lv_anim_set_values(&a, lv_obj_get_y(s->sheet), ph);
	lv_anim_set_duration(&a, UI_MS_SHEET);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
	lv_anim_set_completed_cb(&a, sheet_closed_cb);
	lv_anim_start(&a);
}

// --- empty state, sections ----------------------------------------------------

lv_obj_t *ui_empty_state(lv_obj_t *parent, const lv_image_dsc_t *icon, const char *title, const char *body,
						 const char *action, lv_event_cb_t cb, void *user) {
	lv_obj_t *box = ui_box(parent);
	lv_obj_set_size(box, lv_pct(100), LV_SIZE_CONTENT);
	lv_obj_set_style_pad_all(box, UI_MARGIN, 0);
	lv_obj_set_style_pad_row(box, 12, 0);
	lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	if (icon) {
		lv_obj_t *img = lv_image_create(box);
		lv_image_set_src(img, icon);
		lv_obj_set_style_image_recolor(img, theme()->quiet, 0);
		lv_obj_set_style_image_recolor_opa(img, LV_OPA_COVER, 0);
	}
	lv_obj_t *t = ui_label(box, UI_TEXT_HEADING, title);
	lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
	if (body) {
		lv_obj_t *b = ui_label(box, UI_TEXT_SUPPORT, body);
		lv_obj_set_width(b, lv_pct(100));
		lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_style_text_align(b, LV_TEXT_ALIGN_CENTER, 0);
	}
	if (action) {
		lv_obj_t *btn = ui_button(box, NULL, action, true, cb, user);
		lv_obj_set_style_margin_top(btn, 8, 0);
	}
	return box;
}

lv_obj_t *ui_section(lv_obj_t *parent, const char *title, const char *link, lv_event_cb_t cb, void *user) {
	lv_obj_t *row = ui_box(parent);
	lv_obj_set_size(row, lv_pct(100), 44);
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	ui_label(row, UI_TEXT_BODY_STRONG, title);
	if (link) {
		lv_obj_t *l = ui_label(row, UI_TEXT_SUPPORT, link);
		lv_obj_set_style_text_color(l, theme()->accent, 0);
		lv_obj_set_clickable(l, true);
		lv_obj_set_ext_click_area(l, 16);
		if (cb) {
			lv_obj_add_event_cb(l, cb, LV_EVENT_CLICKED, user);
		}
	}
	return row;
}
