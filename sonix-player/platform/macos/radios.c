// No BlueZ, wpa_cli, pairing, network transfer or radio state changes on the Mac.
// Report unavailable hardware and empty scans rather than starting workers.
#include "src/system/bluetooth/bluetooth.h"
#include "src/system/bluetooth/btlog.h"
#include "src/system/bluetooth/btplayer.h"
#include "src/system/bluetooth/btreceiver.h"
#include "src/system/net/wifi.h"
#include "src/system/net/wifitransfer.h"

void wifi_init(void) {}
bool wifi_available(void) { return false; }
bool wifi_get_enabled(void) { return false; }
void wifi_set_enabled(bool on) {}
void wifi_set_enabled_transient(bool on) {}
void wifi_get_status(wifi_status_t *out) { if (out) *out = (wifi_status_t){.state = WIFI_STATE_OFF}; }
bool wifi_interface_address(char *out, size_t size) {
	if (out && size) *out = 0;
	return false;
}
void wifi_set_status_poll_slow(bool slow) {}
void wifi_scan_start(void) {}
bool wifi_scan_running(void) { return false; }
uint32_t wifi_networks_serial(void) { return 0; }
int wifi_get_networks(wifi_network_t *out, int max) { return 0; }
void wifi_connect(const char *ssid, const char *psk) {}
void wifi_disconnect(void) {}
void wifi_forget(const char *ssid) {}
wifi_op_t wifi_take_op_result(char *out, int size) {
	if (out && size > 0) *out = 0;
	return WIFI_OP_IDLE;
}
wifi_fail_t wifi_last_failure(void) { return WIFI_FAIL_NONE; }
wifi_opkind_t wifi_last_op_kind(void) { return WIFI_OPKIND_CONNECT; }
bool wifi_busy(void) { return false; }
bool wifitransfer_available(void) { return false; }
void wifitransfer_set_accent(uint32_t rgb) {}
void wifitransfer_set_enabled(bool on) {}
bool wifitransfer_get_enabled(void) { return false; }
bool wifitransfer_running(void) { return false; }
void wifitransfer_url(char *out, int size) { if (out && size > 0) *out = 0; }
void wifitransfer_address(char *out, int size) { if (out && size > 0) *out = 0; }
void wifitransfer_watchdog(void) {}

void bluetooth_init(void) {}
bool bluetooth_available(void) { return false; }
bool bluetooth_get_enabled(void) { return false; }
void bluetooth_set_enabled(bool on) {}
void bluetooth_set_enabled_transient(bool on) {}
void bluetooth_notify_resume(void) {}
bool bluetooth_busy(void) { return false; }
bt_state_t bluetooth_get_state(void) { return BT_STATE_OFF; }
const char *bluetooth_local_name(void) { return "HiBy R1"; }
bool bluetooth_set_local_name(const char *name) { return false; }
uint32_t bluetooth_devices_serial(void) { return 0; }
int bluetooth_get_paired(bt_device_t *out, int max) { return 0; }
int bluetooth_get_found(bt_device_t *out, int max) { return 0; }
bool bluetooth_connected_device(bt_device_t *out) { return false; }
void bluetooth_scan_start(void) {}
void bluetooth_scan_stop(void) {}
bool bluetooth_scan_running(void) { return false; }
void bluetooth_refresh(void) {}
void bluetooth_pair(const char *mac) {}
void bluetooth_connect(const char *mac) {}
void bluetooth_disconnect(const char *mac) {}
void bluetooth_forget(const char *mac) {}
bool bluetooth_rename(const char *mac, const char *name) { return false; }
bt_op_t bluetooth_take_op_result(char *out, int size) {
	if (out && size > 0) *out = 0;
	return BT_OP_IDLE;
}
void bluetooth_power_down_stack(void) {}
bool bluetooth_audio_active(void) { return false; }
unsigned bluetooth_output_generation(void) { return 0; }
int bluetooth_get_codecs(char out[][BT_CODEC_MAX], int max, char *selected, int size) {
	if (selected && size > 0) *selected = 0;
	return 0;
}
void bluetooth_refresh_codecs(void) {}
void bluetooth_set_codec(const char *codec) {}
void bluetooth_set_discoverable(bool on) {}
const char *bluetooth_ldac_quality(void) { return "auto"; }
void bluetooth_set_ldac_quality(const char *mode) {}
bool bluetooth_receiver_device(char *mac, int mac_size, char *name, int name_size) {
	if (mac && mac_size > 0) *mac = 0;
	if (name && name_size > 0) *name = 0;
	return false;
}
bool bluetooth_receiver_stream(bt_stream_t *out) { return false; }
int bluetooth_receiver_codecs(char out[][BT_CODEC_MAX], int max, char *selected, int size) {
	return bluetooth_get_codecs(out, max, selected, size);
}
bool bluetooth_receiver_track(bt_track_t *out) { return false; }
void bluetooth_receiver_set_codec(const char *codec) {}
unsigned bluetooth_receiver_stream_serial(void) { return 0; }
bool bluetooth_volume_sync(void) { return false; }
void bluetooth_set_volume_sync(bool on) {}
void bluetooth_notify_volume(int percent) {}
void bluetooth_set_receiver_profile(bool on) {}
void btplayer_init(void) {}
void btlog_init(void) {}
bool btlog_enabled(void) { return false; }
void btlog_set_enabled(bool enabled) {}
const char *btlog_path(void) { return ""; }
bool btreceiver_start(void) { return false; }
void btreceiver_stop(void) {}
bool btreceiver_is_active(void) { return false; }
bool btreceiver_is_streaming(void) { return false; }
unsigned btreceiver_serial(void) { return 0; }
bool btreceiver_key(btreceiver_key_t key) { return false; }
void btreceiver_get_state(btreceiver_state_t *out) { if (out) *out = (btreceiver_state_t){0}; }
