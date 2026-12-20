#include "playback_model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "src/gui/nowplaying/player.h"
#include "src/system/device/power.h"
#include "src/system/library/metadata.h"
#include "src/system/playback/audiobook.h"
#include "src/system/playback/device_state.h"
#include "src/system/streaming/podcast.h"
#include "src/system/streaming/podcastcache.h"

// A quarter of a second: quick enough that a key press on the side of the case
// shows up before the finger has left it, slow enough to cost nothing. Most
// changes do not wait for it at all -- commands and track changes kick.
#define TICK_MS 250

typedef struct {
	playback_model_cb_t cb;
	void *user;
} subscriber_t;

static playback_snapshot_t snap;
static subscriber_t *subs;
static int sub_count;
static void (**release_cbs)(void);
static int release_count;
static lv_timer_t *tick;
static bool initialised;

const playback_snapshot_t *playback_model(void) { return &snap; }

void playback_model_subscribe(playback_model_cb_t cb, void *user) {
	if (!cb) {
		return;
	}
	subscriber_t *grown = realloc(subs, sizeof(*subs) * (size_t)(sub_count + 1));
	if (!grown) {
		fprintf(stderr, "playback_model: out of memory for subscriber %d\n", sub_count + 1);
		return;
	}
	subs = grown;
	subs[sub_count++] = (subscriber_t){cb, user};
	if (initialised) {
		cb(&snap, PLAYBACK_CHANGED_ALL, user);
	}
}

void playback_model_on_cover_release(void (*cb)(void)) {
	void (**grown)(void) = realloc(release_cbs, sizeof(*release_cbs) * (size_t)(release_count + 1));
	if (!grown) {
		return;
	}
	release_cbs = grown;
	release_cbs[release_count++] = cb;
}

static void notify(unsigned changes) {
	if (!changes) {
		return;
	}
	for (int i = 0; i < sub_count; i++) {
		subs[i].cb(&snap, changes, subs[i].user);
	}
}

// The player is about to free the cover: everyone drops it first, then hears
// that the art changed so they can put up the placeholder or the next one.
static void cover_released(void) {
	for (int i = 0; i < release_count; i++) {
		release_cbs[i]();
	}
	if (snap.cover) {
		snap.cover = NULL;
		notify(PLAYBACK_CHANGED_ART);
	}
}

static void read_state(playback_snapshot_t *out) {
	device_state_t state;
	device_state_get(&state);
	memset(out, 0, sizeof(*out));

	out->live = state.live;
	out->playing = state.status == AUDIO_STATUS_PLAYING;
	out->loaded = state.live || state.current_file[0];
	snprintf(out->path, sizeof(out->path), "%s", state.live ? state.metadata.title : state.current_file);

	if (state.live) {
		snprintf(out->title, sizeof(out->title), "%s", state.metadata.title);
		snprintf(out->artist, sizeof(out->artist), "%s", state.metadata.artist);
	} else if (state.current_file[0]) {
		const char *slash = strrchr(state.current_file, '/');
		const char *name = slash ? slash + 1 : state.current_file;
		if (state.metadata.title[0]) {
			snprintf(out->title, sizeof(out->title), "%s", state.metadata.title);
		} else {
			// The file name without its extension stands in for a missing tag.
			snprintf(out->title, sizeof(out->title), "%s", name);
			char *dot = strrchr(out->title, '.');
			if (dot && dot != out->title) {
				*dot = '\0';
			}
		}
		const char *artist = metadata_shown_artist(&state.metadata);
		snprintf(out->artist, sizeof(out->artist), "%s", artist ? artist : "");
		snprintf(out->album, sizeof(out->album), "%s", state.metadata.album);
		bool book = audiobook_is_playing();
		out->spoken = book || podcastcache_is_episode(state.current_file);
		if (out->spoken) {
			out->jump_back = book ? audiobook_skip_back() : podcast_skip_back();
			out->jump_forward = book ? audiobook_skip_forward() : podcast_skip_forward();
		}
	}

	out->position = state.progress_current_secs;
	out->duration = state.progress_total_secs;
	out->queue_count = state.live ? 0 : playlist_count();
	out->queue_index = state.live ? -1 : playlist_current_index();
	out->queue_revision = playlist_revision();
	out->mode = playlist_get_mode();
	out->cover = out->loaded ? player_cover_image() : NULL;
}

static unsigned diff(const playback_snapshot_t *a, const playback_snapshot_t *b) {
	unsigned changes = 0;
	if (a->loaded != b->loaded || a->live != b->live || strcmp(a->path, b->path) ||
		strcmp(a->title, b->title) || strcmp(a->artist, b->artist) || a->spoken != b->spoken) {
		changes |= PLAYBACK_CHANGED_TRACK;
	}
	if (a->playing != b->playing) {
		changes |= PLAYBACK_CHANGED_STATE;
	}
	if (floor(a->position) != floor(b->position) || fabs(a->duration - b->duration) >= 0.5) {
		changes |= PLAYBACK_CHANGED_POSITION;
	}
	if (a->queue_count != b->queue_count || a->queue_index != b->queue_index ||
		a->queue_revision != b->queue_revision) {
		changes |= PLAYBACK_CHANGED_QUEUE;
	}
	if (a->mode != b->mode) {
		changes |= PLAYBACK_CHANGED_MODE;
	}
	if (a->cover != b->cover) {
		changes |= PLAYBACK_CHANGED_ART;
	}
	return changes;
}

static void refresh(void) {
	playback_snapshot_t next;
	read_state(&next);
	unsigned changes = diff(&snap, &next);
	snap = next;
	notify(changes);
}

static void tick_cb(lv_timer_t *timer) {
	(void)timer;
	// With the panel dark nothing is looked at; the wake hook kicks on the way
	// back so the first frame is current.
	if (!power_screen_is_on()) {
		return;
	}
	refresh();
}

void playback_model_kick(void) {
	if (initialised) {
		refresh();
	}
}

void playback_model_init(void) {
	if (initialised) {
		return;
	}
	read_state(&snap);
	initialised = true;
	// Whoever subscribed before the model existed gets the first picture now.
	notify(PLAYBACK_CHANGED_ALL);
	player_set_cover_release_cb(cover_released);
	tick = lv_timer_create(tick_cb, TICK_MS, NULL);
	power_pause_in_standby(tick);
}

void playback_cmd_prev(void) {
	player_screen_prev();
	playback_model_kick();
}

void playback_cmd_next(void) {
	player_screen_next();
	playback_model_kick();
}

void playback_cmd_toggle(void) {
	player_key_play_pause();
	playback_model_kick();
}

bool playback_cmd_play_index(int index) {
	if (index < 0 || index >= playlist_count()) {
		return false;
	}
	if (index == playlist_current_index()) {
		if (!snap.playing) {
			player_key_play_pause();
		}
		playback_model_kick();
		return true;
	}
	bool ok = device_state_play_queue_index(index);
	if (ok) {
		player_refresh_now_playing();
	}
	playback_model_kick();
	return ok;
}

void playback_format_time(double seconds, char *out, size_t size) {
	if (seconds < 0 || isnan(seconds)) {
		seconds = 0;
	}
	long total = (long)seconds;
	long h = total / 3600, m = (total / 60) % 60, s = total % 60;
	if (h > 0) {
		snprintf(out, size, "%ld:%02ld:%02ld", h, m, s);
	} else {
		snprintf(out, size, "%ld:%02ld", m, s);
	}
}
