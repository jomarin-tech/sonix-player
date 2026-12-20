#include "src/gui/nowplaying/cover.h"
#include "src/gui/shell/gui.h"
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/audio.h"
#include "src/system/audio/usbaudio.h"
#include "src/system/core/logging.h"
#include "src/system/device/adb.h"
#include "src/system/device/bootlogo.h"
#include "src/system/device/clock.h"
#include "src/system/device/power.h"
#include "src/system/device/system.h"
#include "src/system/device/usb.h"
#include "src/system/input/keymap.h"
#include "src/system/library/audiobookdb.h"
#include "src/system/library/library.h"
#include "src/system/streaming/podcastsubs.h"
#include "src/system/streaming/radio.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// The virtual card is a directory. No block devices or hotplug services.
static const char *card;
static battery_config_t battery;
static char capacity[8] = "85";
static bool charging, suppressed;

void system_start_services(system_config_t *cfg, system_notification_cb_t notify, void *user) {
	card = cfg->storage_cfg->mount_point;
	battery = *cfg->battery_cfg;
	sync_battery_from_sysfs();
	audio_init();
}
const char *storage_sd_root(void) { return card; }
const char *storage_sd_device(void) { return NULL; }
bool storage_card_attached(void) {
	struct stat st;
	return card && stat(card, &st) == 0 && S_ISDIR(st.st_mode);
}
bool storage_sd_ready(void) { return storage_card_attached(); }
bool storage_sd_writable(void) { return storage_sd_ready() && access(card, W_OK) == 0; }
void storage_card_files_recheck(void) {
	if (!storage_sd_ready()) return;
	library_reopen_if_replaced();
	audiobookdb_reopen_if_replaced();
	radio_store_reopen_if_replaced();
	podcastsubs_reload_if_replaced();
	cover_cache_reopen_if_replaced();
}

void sync_battery_from_sysfs(void) {
	FILE *file = battery.battery_capacity_file ? fopen(battery.battery_capacity_file, "r") : NULL;
	if (file) {
		int percent;
		if (fscanf(file, "%d", &percent) == 1 && percent >= 0 && percent <= 100)
			snprintf(capacity, sizeof(capacity), "%d", percent);
		fclose(file);
	}
	file = battery.battery_status_file ? fopen(battery.battery_status_file, "r") : NULL;
	if (file) {
		char status[32] = "";
		if (fscanf(file, "%31s", status) == 1)
			charging = strcmp(status, "Charging") == 0 || strcmp(status, "Full") == 0;
		fclose(file);
	}
}
char *read_battery_percent(void) { return capacity; }
bool read_battery_charging(void) { return charging && !suppressed; }
int read_battery_millivolts(void) { return -1; }
void system_suppress_charging(bool on) { suppressed = on; }

static int step = VOLUME_STEP_MIN;
static bool lock_enabled, locked, volume_down, chord;
void input_set_key_lock(bool on) {
	lock_enabled = on;
	if (!on) locked = false;
}
void input_set_volume_step(int percent) {
	step = percent < VOLUME_STEP_MIN ? VOLUME_STEP_MIN : percent > VOLUME_STEP_MAX ? VOLUME_STEP_MAX : percent;
}

// SDL delivers physical button identities. Apply the user's key mapping on
// the UI thread, where changing a volume profile is safe.
static void button_press(void *data) {
	int code = (int)(intptr_t)data;
	if (locked && !power_screen_is_on()) return;
	keymap_action_t action = keymap_get(code);
	switch (action) {
	case KEYMAP_ACTION_VOLUME_UP:
	case KEYMAP_ACTION_VOLUME_DOWN:
		change_volume_percent(action == KEYMAP_ACTION_VOLUME_UP ? step : -step);
		gui_notify_volume(get_volume_percent());
		break;
	case KEYMAP_ACTION_PLAY_PAUSE: gui_notify_key(GUI_KEY_PLAY_PAUSE); break;
	case KEYMAP_ACTION_NEXT: gui_notify_key(GUI_KEY_NEXT); break;
	case KEYMAP_ACTION_PREV: gui_notify_key(GUI_KEY_PREV); break;
	default: break;
	}
}
void input_host_button(int code, bool down) {
	static uint32_t pressed;
	if (code == KEYMAP_BTN_COUNT) {
		if (down) {
			pressed = SDL_GetTicks();
			chord = lock_enabled && volume_down && !power_screen_is_on();
			if (chord) locked = !locked;
		} else if (!chord) {
			if (SDL_GetTicks() - pressed >= 800) gui_notify_power_menu();
			else power_notify_power_button();
		}
	} else {
		if (code == KEYMAP_BTN_VOL_DOWN) volume_down = down;
		if (down) gui_post(button_press, (void *)(intptr_t)code);
	}
}

// Read the host clock. No RTC, NTP worker or changes to macOS time.
static struct tm local_time(void) {
	time_t now = time(NULL);
	struct tm local = {0};
	localtime_r(&now, &local);
	return local;
}
bool clock_is_set(void) { return true; }
void clock_init(void) {}
bool clock_set(int year, int month, int day, int hour, int minute) { return false; }
void clock_remember(void) {}
bool clock_utc_offset_known(void) { return true; }
int clock_utc_offset_minutes(void) { return (int)(local_time().tm_gmtoff / 60); }
bool clock_dst_enabled(void) { return local_time().tm_isdst > 0; }
void clock_set_dst(bool on) {}
void clock_set_utc_offset_minutes(int minutes) {}
bool clock_auto_enabled(void) { return true; }
void clock_set_auto(bool on) {}
bool clock_network_sync_now(void) { return false; }
unsigned clock_network_sync_result(bool *running, bool *ok) {
	if (running) *running = false;
	if (ok) *ok = false;
	return 0;
}
bool clock_zone_automatic(void) { return true; }
const char *clock_zone_name(void) { return local_time().tm_zone; }
bool clock_poll(void) { return false; }
void clock_set_change_hook(void (*hook)(void)) {}
bool clock_resync(void) { return false; }

void logging_init(void) { setvbuf(stdout, NULL, _IOLBF, 0); }
const char *logging_path(void) { return ""; }
void logging_set_to_sd(bool enabled) {}
bool logging_to_sd(void) { return false; }
bool adb_is_running(void) { return false; }
bool adb_set_enabled(bool on) { return !on; }
void adb_apply_saved_state(void) {}
void bootlogo_follow(bool dark, int accent) {}
bool bootlogo_has_custom(void) { return false; }
bool bootlogo_make_custom(const char *path, int w, int h) { return false; }
void bootlogo_clear_custom(void) {}
bool usb_storage_active(void) { return false; }
void usb_set_dac_mode(bool on) {}
bool usb_vbus_present(void) { return false; }
const char *usb_product(void) { return "HiBy R1"; }
bool usbaudio_init(void) { return false; }
void usbaudio_poll(void) {}
bool usbaudio_active(void) { return false; }
void usbaudio_apply_volume(int percent) {}
bool usbaudio_has_volume_control(void) { return false; }
