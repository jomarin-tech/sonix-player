// Local files use the same decoders and signal processing as the player.
// Queue short blocks so neither LVGL nor Core Audio has to decode in a callback.
#include "src/system/audio/audio.h"
#include "src/system/audio/alsa-controls.h"
#include "src/system/audio/eq.h"
#include "src/system/audio/replaygain.h"
#include "src/system/audio/speed.h"
#include "src/system/decode/decode.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static SDL_AudioDeviceID output;
static decoder_t *decoder;
static speed_t *stretch;
static char track[1024];
static audio_status_t status;
static int rate, channels;
static uint64_t cursor, total;
static double speed = 1;
static bool ready, completed;
static void (*on_end)(void);
static atomic_bool gapless, bit_perfect;

static int fill(void *user, short *samples, int frames) {
	return (int)decoder_read_pcm_frames_s16(user, frames, samples);
}

static unsigned queued(void) {
	return output ? SDL_GetQueuedAudioSize(output) / (sizeof(short) * channels) : 0;
}

static void close_track(void) {
	if (output) SDL_CloseAudioDevice(output);
	output = 0;
	speed_close(stretch);
	stretch = NULL;
	decoder_close(decoder);
	decoder = NULL;
	cursor = total = 0;
	rate = channels = 0;
	status = AUDIO_STATUS_STOPPED;
	track[0] = 0;
	completed = false;
}

static void *pump(void *unused) {
	short samples[1024 * 2];
	for (;;) {
		pthread_mutex_lock(&lock);
		while (status != AUDIO_STATUS_PLAYING) pthread_cond_wait(&wake, &lock);
		unsigned pending = queued();
		void (*notify)(void) = NULL;
		int frames = 0;
		if (pending < rate / 12) {
			uint64_t consumed;
			if (stretch) {
				frames = speed_pull(stretch, samples, 1024, fill, decoder, &consumed);
			} else {
				frames = fill(decoder, samples, 1024);
				consumed = frames;
			}
			if (frames > 0) {
				if (!bit_perfect) {
					replaygain_process(samples, frames, channels);
					eq_process(samples, frames, channels, rate);
				}
				// Always respect the simulator's volume, including mute.
				double gain = get_volume_percent() / 100.0;
				gain *= gain;
				for (int i = 0; i < frames * channels; i++) samples[i] *= gain;
				if (SDL_QueueAudio(output, samples, frames * channels * sizeof(short)) == 0) {
					cursor += consumed;
				} else {
					fprintf(stderr, "audio: %s\n", SDL_GetError());
					close_track();
				}
			} else if (!pending) {
				close_track();
				completed = true;
				notify = on_end;
			}
		}
		pthread_mutex_unlock(&lock);
		// The hook posts back to the UI, which may immediately load another file.
		if (notify) notify();
		if (!frames) SDL_Delay(5);
	}
	return NULL;
}

int audio_init(void) {
	pthread_t thread;
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) || pthread_create(&thread, NULL, pump, NULL)) {
		fprintf(stderr, "audio: simulator output unavailable: %s\n", SDL_GetError());
		return -1;
	}
	pthread_detach(thread);
	ready = true;
	return 0;
}

static void seek_locked(double seconds) {
	if (!decoder || !isfinite(seconds)) return;
	double frame = fmax(0, seconds) * rate;
	if (total && frame >= total) frame = total - 1;
	if (frame >= (double)UINT64_MAX || !decoder_seek_to_frame(decoder, (uint64_t)frame)) return;
	if (output) SDL_ClearQueuedAudio(output);
	speed_reset(stretch);
	cursor = (uint64_t)frame;
}

static bool start_locked(void) {
	if (!output) {
		SDL_AudioSpec spec = {.freq = rate, .format = AUDIO_S16SYS, .channels = channels, .samples = 512};
		output = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
		if (!output) {
			fprintf(stderr, "audio: %s\n", SDL_GetError());
			return false;
		}
	}
	SDL_PauseAudioDevice(output, 0);
	status = AUDIO_STATUS_PLAYING;
	pthread_cond_signal(&wake);
	return true;
}

static int load(const char *path, double start, bool paused) {
	if (!ready || !path || !*path) return -1;
	pthread_mutex_lock(&lock);
	close_track();
	decoder = decoder_open(path, decode_detect_format(path));
	if (!decoder || (decoder_passthrough(decoder) && !decoder_dsd_to_pcm(decoder))) goto fail;
	rate = decoder_sample_rate(decoder);
	channels = decoder_channels(decoder);
	if (rate <= 0 || channels < 1 || channels > 2) goto fail;
	total = decoder_total_pcm_frames(decoder);
	stretch = speed_open(channels, rate);
	speed_set_factor(stretch, speed);
	snprintf(track, sizeof(track), "%s", path);
	if (start > 0) seek_locked(start);
	status = AUDIO_STATUS_PAUSED;
	if (!paused && !start_locked()) goto fail;
	pthread_mutex_unlock(&lock);
	return 0;
fail:
	fprintf(stderr, "audio: cannot play %s\n", path);
	close_track();
	pthread_mutex_unlock(&lock);
	return -1;
}

int audio_play(const char *path) { return load(path, 0, false); }
int audio_play_at(const char *path, double start) { return load(path, start, false); }
int audio_play_paused(const char *path, double start) { return load(path, start, true); }
void audio_pause(void) {
	pthread_mutex_lock(&lock);
	if (status == AUDIO_STATUS_PLAYING) {
		SDL_PauseAudioDevice(output, 1);
		status = AUDIO_STATUS_PAUSED;
	}
	pthread_mutex_unlock(&lock);
}
void audio_resume(void) {
	pthread_mutex_lock(&lock);
	if (status == AUDIO_STATUS_PAUSED) start_locked();
	pthread_mutex_unlock(&lock);
}
void audio_stop(void) {
	pthread_mutex_lock(&lock);
	close_track();
	pthread_mutex_unlock(&lock);
}
void audio_get_current_file(char *out, size_t size) {
	pthread_mutex_lock(&lock);
	if (out && size) snprintf(out, size, "%s", track);
	pthread_mutex_unlock(&lock);
}
void audio_seek(double seconds) {
	pthread_mutex_lock(&lock);
	seek_locked(seconds);
	pthread_mutex_unlock(&lock);
}
void audio_get_progress(double *current, double *duration) {
	pthread_mutex_lock(&lock);
	if (current) *current = rate ? fmax(0, cursor - queued() * speed) / rate : 0;
	if (duration) *duration = rate ? (double)total / rate : 0;
	pthread_mutex_unlock(&lock);
}
void audio_set_speed(double factor) {
	pthread_mutex_lock(&lock);
	speed = isfinite(factor) ? fmax(0.25, fmin(4, factor)) : 1;
	speed_set_factor(stretch, speed);
	pthread_mutex_unlock(&lock);
}
void audio_get_stream_info(int *hz, int *count) {
	pthread_mutex_lock(&lock);
	if (hz) *hz = rate;
	if (count) *count = channels;
	pthread_mutex_unlock(&lock);
}
void audio_get_stream_codec(char *out, size_t size) {
	pthread_mutex_lock(&lock);
	if (out && size) snprintf(out, size, "%s", decoder_codec_name(decoder));
	pthread_mutex_unlock(&lock);
}
bool audio_take_completion(void) {
	pthread_mutex_lock(&lock);
	bool result = completed;
	completed = false;
	pthread_mutex_unlock(&lock);
	return result;
}
void audio_set_completion_hook(void (*hook)(void)) {
	pthread_mutex_lock(&lock);
	on_end = hook;
	pthread_mutex_unlock(&lock);
}
#define AUDIO_QUERY(type, name, value) \
	type name(void) { \
		pthread_mutex_lock(&lock); \
		type result = (value); \
		pthread_mutex_unlock(&lock); \
		return result; \
	}
AUDIO_QUERY(audio_status_t, audio_get_status, status)
AUDIO_QUERY(double, audio_get_speed, speed)
AUDIO_QUERY(int, audio_get_stream_bits, decoder ? decoder_source_bits(decoder) : 0)
AUDIO_QUERY(int, audio_get_stream_bitrate_kbps, decoder_bitrate_kbps(decoder))
AUDIO_QUERY(int, audio_get_dsd_multiple, decoder_dsd_multiple(decoder))
AUDIO_QUERY(bool, audio_stream_is_lossy, decoder_is_lossy(decoder))
AUDIO_QUERY(bool, audio_device_is_open, output != 0)
#undef AUDIO_QUERY

void audio_set_gapless(bool on) { gapless = on; }
bool audio_get_gapless(void) { return gapless; }
void audio_set_bit_perfect(bool on) { bit_perfect = on; }
bool audio_get_bit_perfect(void) { return bit_perfect; }
void audio_set_fade(bool enabled, int seconds) {}
void audio_get_output_device(char *out, size_t size) { if (out && size) snprintf(out, size, "SDL"); }
bool audio_output_is_bluetooth(void) { return false; }
long audio_quiet_ms(void) { return 60000; }
bool audio_suspend_freeze(int timeout_ms) { audio_pause(); return true; }
void audio_park_output_before_suspend(void) {}
void audio_start_output_reinit_after_resume(void) {}
void audio_set_external_release_cb(bool (*cb)(void)) {}
bool audio_external_wanted(void) { return false; }
bool audio_external_begin(int rate, int channels, int bits) { return false; }
bool audio_external_begin_latency(int rate, int channels, int bits, int ms) { return false; }
bool audio_external_begin_yielding(int rate, int channels, int bits, int ms) { return false; }
int audio_external_write(const void *frames, int count) { return -1; }
void audio_external_end(void) {}
