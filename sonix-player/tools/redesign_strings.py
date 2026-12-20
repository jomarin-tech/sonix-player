#!/usr/bin/env python3
"""Adds the Sonix R1 redesign's interface texts to every language file.

A key missing from a language file shows up on screen as the raw key, so each
new text goes into every file. English is the source; a language without its
own translation yet gets the English text, marked in a section of its own so a
translator can find it. Existing entries are never overwritten. Run after
adding a key below:

    python3 tools/redesign_strings.py
"""

from pathlib import Path

LANG_DIR = Path(__file__).resolve().parents[2] / "sonix-packer/assets/R1/usr/resource/sonix/language"
SECTION = "; --- Sonix R1 redesign"

STRINGS = {
    # playback screensaver
    "saver_unknown_track": "Unknown track",
    "saver_source_local": "LOCAL MUSIC",
    "saver_source_radio": "RADIO",
    "saver_source_spoken": "SPOKEN AUDIO",
    "saver_queue": "Queue",
    "saver_track": "track",
    "saver_tracks": "tracks",
    "saver_playing": "Playing",
    "saver_paused": "Paused",
    "saver_more_in_queue": "%d more in the queue",
    "saver_up_next": "Up next",
    "saver_manage_queue": "Manage queue",
    "saver_swipe_to_unlock": "Swipe up to use the controls",
    "saver_swipe_to_return": "Swipe up to return",
    "saver_nothing_playing": "Nothing playing",
    "saver_nothing_playing_body": "Choose something from your library and the controls will be here when you wake the player.",
    "saver_open_library": "Open library",
    "day_sunday": "Sunday",
    "day_monday": "Monday",
    "day_tuesday": "Tuesday",
    "day_wednesday": "Wednesday",
    "day_thursday": "Thursday",
    "day_friday": "Friday",
    "day_saturday": "Saturday",
    # now playing
    "player_now_playing": "Now playing",
    "player_lyrics": "Lyrics",
    "player_no_lyrics": "No lyrics for this track",
    # track actions
    "queue_play_next": "Play next",
    "queue_add_to_end": "Add to end of queue",
    "queue_toast_play_next": "Plays next",
    "queue_toast_added_end": "Added to the end of the queue",
    "action_undo": "Undo",
    # home
    "home_morning": "Good morning",
    "home_afternoon": "Good afternoon",
    "home_evening": "Good evening",
    "home_welcome": "Welcome back",
    "home_tagline": "Your music. A little closer.",
    "home_continue": "CONTINUE LISTENING",
    "home_resume": "Resume",
    "home_open_player": "Open player",
    "home_start_hint": "Pick an album, a folder or a playlist and it will wait for you here.",
    "home_recent": "Recently played",
    "home_folders": "Folders",
    # settings
    "saver_touch_lock": "Touch lock on screensaver",
    "settings_group_playback": "Playback",
    "settings_group_playback_desc": "Queue, resume, gapless, library",
    "settings_group_sound": "Sound & outputs",
    "settings_group_sound_desc": "EQ, effects, volume, DAC",
    "settings_group_appearance": "Appearance & screen",
    "settings_group_appearance_desc": "Theme, screensaver, text",
    "settings_group_buttons": "Buttons",
    "settings_group_buttons_desc": "Presses and shortcuts",
    "settings_group_connectivity": "Connectivity",
    "settings_group_connectivity_desc": "Wi-Fi, Bluetooth, transfer",
    "settings_group_power": "Power & system",
    "settings_group_power_desc": "Battery, updates, device",
    # folder playlists
    "playlist_folders_heading": "Folders on your card",
    # dock
    "dock_home": "Home",
    "dock_library": "Library",
    "dock_settings": "Settings",
}


def keys_in(text):
    keys = set()
    for line in text.splitlines():
        line = line.strip()
        if line and not line.startswith((";", "[")) and "=" in line:
            keys.add(line.split("=", 1)[0].strip())
    return keys


def main():
    for path in sorted(LANG_DIR.glob("*.ini")):
        text = path.read_text(encoding="utf-8")
        have = keys_in(text)
        missing = [k for k in STRINGS if k not in have]
        if not missing:
            continue
        if SECTION not in text:
            text = text.rstrip("\n") + f"\n\n{SECTION}\n"
        else:
            text = text.rstrip("\n") + "\n"
        text += "".join(f"{k} = {STRINGS[k]}\n" for k in missing)
        path.write_text(text, encoding="utf-8")
        print(f"{path.name}: added {len(missing)}")


if __name__ == "__main__":
    main()
