#ifndef PLAYBACK_MODEL_H
#define PLAYBACK_MODEL_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include "src/system/playback/playlist.h"

// One presentation of what is playing, shared by every surface that shows it:
// the playback screensaver and its queue sheet, the mini-player, Now Playing's
// neighbours, the control centre. Before this each of those polled
// device_state on its own timer and noticed a track change at its own pace;
// now one tick (and an immediate kick after any command or track change) diffs
// a single snapshot and tells subscribers exactly what moved.
//
// It is a presentation model, not a store: the authority stays with
// device_state and the queue in playlist.c. Commands go through the same paths
// the player's own buttons use, so the screensaver's Next is exactly the
// player's Next (restart-after-3-seconds, ten-second jumps on a book, a
// station change on a radio).

typedef enum {
	PLAYBACK_CHANGED_TRACK = 1u << 0,	 // a different file or station, or new tags
	PLAYBACK_CHANGED_STATE = 1u << 1,	 // playing / paused / stopped
	PLAYBACK_CHANGED_POSITION = 1u << 2, // the whole-second position or the length
	PLAYBACK_CHANGED_QUEUE = 1u << 3,	 // entries, order or the current index
	PLAYBACK_CHANGED_MODE = 1u << 4,	 // repeat / shuffle
	PLAYBACK_CHANGED_ART = 1u << 5,		 // the decoded cover appeared or went away
	PLAYBACK_CHANGED_ALL = 0x3f,
} playback_change_t;

typedef struct {
	bool loaded;   // something is loaded: a file or a station
	bool live;	   // a radio station: no position, no queue of files
	bool playing;  // audio is running (not paused, not stopped)
	bool spoken;   // an audiobook or a podcast episode: skips are time jumps
	int jump_back, jump_forward; // seconds, for a spoken track
	char path[512];
	char title[256];  // the tag, or the file name when there is none
	char artist[256]; // metadata_shown_artist()
	char album[256];
	double position; // seconds
	double duration; // seconds; 0 when unknown or live
	int queue_index; // position in playback order; -1 when empty
	int queue_count;
	unsigned queue_revision;
	playback_mode_t mode;
	// The player's decoded cover, borrowed. NULL when the track has none or it
	// has not been decoded yet. Never hold it past a PLAYBACK_CHANGED_ART
	// notification: the player frees it at the next track change.
	const lv_image_dsc_t *cover;
} playback_snapshot_t;

typedef void (*playback_model_cb_t)(const playback_snapshot_t *now, unsigned changes, void *user);

// Call once from gui_init, after player_init.
void playback_model_init(void);

const playback_snapshot_t *playback_model(void);

// Calls `cb` with every change from now on. Subscribers live for the life of
// the interface; there is no unsubscribe.
void playback_model_subscribe(playback_model_cb_t cb, void *user);

// Re-reads the state now rather than at the next tick. Called after any
// command and by the player whenever the track changes underneath it.
void playback_model_kick(void);

// Holders of the borrowed cover register here; each is called immediately
// before the player frees it. This is the player's single release hook fanned
// out to everyone who needs it.
void playback_model_on_cover_release(void (*cb)(void));

// Commands. Each goes through the player's own path and then kicks the model.
void playback_cmd_prev(void);
void playback_cmd_next(void);
void playback_cmd_toggle(void);
bool playback_cmd_play_index(int index);

// "3:07" / "1:02:44". `out` needs at least 12 bytes.
void playback_format_time(double seconds, char *out, size_t size);

#endif // PLAYBACK_MODEL_H
