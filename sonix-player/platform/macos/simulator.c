#include "simulator.h"

#include <SDL2/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "src/gui/library/music.h"
#include "src/gui/nowplaying/player.h"
#include "src/gui/settings/settings.h"
#include "src/gui/shell/main_menu.h"
#include "src/gui/shell/switcher.h"
#include "src/system/core/config.h"
#include "src/system/device/screenshot.h"
#include "src/system/device/system.h"
#include "src/system/library/library.h"

void macos_prepare_library(void) {
	const char *paths = getenv("SONIX_DEMO_QUEUE");
	if (!library_track_count() || getenv("SONIX_RESCAN")) library_scan_start(storage_sd_root());
	// Respect the user's own session when Remember track is enabled.
	if (!paths || !*paths || config_get_bool("player", "remember_track", false)) return;

	char *queue = strdup(paths);
	if (!queue) return;
	const char *list[3];
	int count = 0;
	char *save = NULL;
	for (char *p = strtok_r(queue, "\n", &save); p && count < 3; p = strtok_r(NULL, "\n", &save)) {
		list[count++] = p;
	}
	if (count) player_restore_list(list, count, 0, true, list[0], 0);
	free(queue);
}

// Invoked via gui_post so the SDL watcher never manipulates LVGL objects.
void macos_shortcut(void *key) {
	switch ((intptr_t)key) {
	case SDLK_3: player_sheet_open(false); return;
	case SDLK_5: screenshot_request(); return;
	}
	if (player_sheet_is_open()) player_sheet_close(false);
	switch ((intptr_t)key) {
	case SDLK_1:
		screen_history_reset();
		switch_screen_no_history(main_menu_screen);
		break;
	case SDLK_2: switch_screen(music_screen); break;
	case SDLK_4: switch_screen(settings_screen); break;
	}
}
